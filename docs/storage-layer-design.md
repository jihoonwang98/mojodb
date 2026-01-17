# Storage Layer 개선: Variable-Length Row Data 지원

## 1. 문제 정의

### 현재 구조 (Phase 1)
```c
typedef i64 BTreeKey;        // 8-byte PRIMARY KEY
typedef i64 BTreeValue;      // 8-byte value (고정)

typedef struct __attribute__((packed)) {
    BTreeKey   key;      /* 8 bytes */
    BTreeValue value;    /* 8 bytes */
} LeafCell;  // 총 16 bytes 고정
```

**제약사항**:
- LeafCell 크기가 16바이트로 고정
- BTreeValue가 i64로 고정되어 가변 길이 row data 저장 불가
- 현재 INSERT는 PRIMARY KEY만 저장 (value=0)
- 현재 SELECT는 빈 ResultSet 반환

### 요구사항
- **가변 길이 row data 저장**: INTEGER + TEXT 컬럼 조합 (최대 4108 bytes)
- **Row 직렬화 지원**: row_serialize()로 생성된 바이트 배열 저장
- **Row 역직렬화 지원**: 저장된 바이트 배열을 Row 구조체로 복원
- **B-tree 불변식 유지**: split threshold, half-full requirement

## 2. 설계 방안

### 2.1 새로운 LeafCell 구조

```c
// 기존 BTreeValue 타입 변경
typedef struct {
    u32 size;        // payload 크기 (바이트)
    u8* data;        // payload 데이터 포인터 (row_serialize 결과)
} BTreeValue;

// 새로운 LeafCell 구조 (가변 길이)
typedef struct __attribute__((packed)) {
    BTreeKey key;           // 8 bytes - PRIMARY KEY
    u32 payload_size;       // 4 bytes - row data 크기
    u8 payload[];           // variable - serialized row data
} LeafCell;

// Cell 크기 계산 매크로
#define LEAF_CELL_HEADER_SIZE (sizeof(BTreeKey) + sizeof(u32))  // 12 bytes
#define LEAF_CELL_SIZE(payload_size) (LEAF_CELL_HEADER_SIZE + (payload_size))
```

### 2.2 Page 내 Cell 배치

**변경 전** (고정 크기):
```
Page (4096 bytes)
├─ Header (18 bytes)
├─ Cell Pointer Array → [ptr0][ptr1][ptr2]... (grows forward)
│  └─ 각 pointer: 2 bytes
├─ Free Space
└─ Cell Content Area ← [Cell2][Cell1][Cell0] (grows backward)
   └─ 각 cell: 16 bytes 고정
```

**변경 후** (가변 크기):
```
Page (4096 bytes)
├─ Header (18 bytes)
├─ Cell Pointer Array → [ptr0][ptr1][ptr2]... (grows forward)
│  └─ 각 pointer: 2 bytes
├─ Free Space
└─ Cell Content Area ← [Cell2][Cell1][Cell0] (grows backward)
   └─ 각 cell: 12 + payload_size bytes (가변)
```

**Cell 내부 구조**:
```
LeafCell (가변 길이)
├─ key: 8 bytes (PRIMARY KEY)
├─ payload_size: 4 bytes (row data 크기)
└─ payload: payload_size bytes (serialized row data)
```

### 2.3 Max Cells 계산

**이전**: 고정 크기 기반
```c
#define LEAF_NODE_MAX_CELLS  (4078 / (16 + 2))  // 226 cells
```

**이후**: 동적 계산 (최악의 경우)
```c
// 최소 row 크기: INTEGER 컬럼 1개 = 8 bytes
// 최소 cell 크기: 12 + 8 = 20 bytes
// 최대 cells: 4078 / (20 + 2) = 185 cells

// 최대 row 크기: INTEGER + TEXT(4096) = 4104 bytes
// 최대 cell 크기: 12 + 4104 = 4116 bytes
// 최소 cells: 4078 / (4116 + 2) = 0 cells (한 페이지에 1개만!)

// 실제로는 cell이 페이지를 넘을 수 없으므로:
// - cell_size + CELL_POINTER_SIZE <= LEAF_NODE_USABLE_SIZE
// - payload_size <= 4078 - 12 - 2 = 4064 bytes
```

**참고**: 현재 row.h의 MAX_TEXT_LENGTH = 4096이므로 최대 payload는 약 4108 bytes가 될 수 있음. 이는 한 페이지에 들어가지 않을 수 있으므로, MAX_TEXT_LENGTH를 4000으로 줄이거나, overflow page 메커니즘을 추가해야 함.

**단기 해결책**: MAX_TEXT_LENGTH를 4000으로 제한하여 한 cell이 한 page에 항상 들어가도록 보장
```c
// row.h
#define MAX_TEXT_LENGTH 4000  // 기존 4096에서 변경
```

### 2.4 함수 시그니처 변경

#### btree_insert()
```c
// 이전
Status btree_insert(BTree* btree, BTreeKey key, BTreeValue value);
// value는 i64

// 이후
Status btree_insert(BTree* btree, BTreeKey key, const u8* payload, u32 payload_size);
// payload는 row_serialize() 결과
```

#### btree_search()
```c
// 이전
Status btree_search(const BTree* btree, BTreeKey key, BTreeValue* value_out);
// value_out은 i64*

// 이후
Status btree_search(const BTree* btree, BTreeKey key, u8** payload_out, u32* size_out);
// payload_out: 할당된 payload 복사본 (호출자가 free 필요)
// size_out: payload 크기
```

#### btree_delete()
```c
// 변경 없음 (key만 필요)
Status btree_delete(BTree* btree, BTreeKey key);
```

#### btree_update()
```c
// 신규 추가
Status btree_update(BTree* btree, BTreeKey key, const u8* new_payload, u32 new_payload_size);
```

## 3. 구현 계획

### 3.1 Phase 1: 기본 구조 변경
1. ✅ `include/row.h`: MAX_TEXT_LENGTH를 4000으로 변경
2. ✅ `include/btree.h`: BTreeValue 타입 변경, LeafCell 구조 변경, 함수 시그니처 변경
3. ✅ Cell 크기 계산 매크로 추가

### 3.2 Phase 2: Cell 조작 함수 수정
1. ✅ `btree_insert()`: payload 저장 로직 변경
2. ✅ `btree_search()`: payload 반환 로직 변경
3. ✅ Cell 할당 코드: `LEAF_CELL_SIZE` → `LEAF_CELL_SIZE(payload_size)` 변경

### 3.3 Phase 3: Split 로직 수정
1. ✅ `split_root_leaf()`: 가변 크기 cell 처리
2. ✅ `split_non_root_leaf()`: 가변 크기 cell 처리
3. ✅ Cell 배열 복사: memcpy 대신 개별 cell 복사

### 3.4 Phase 4: Executor 통합
1. ✅ `execute_insert()`: row_serialize() 호출, btree_insert()에 payload 전달
2. ✅ `execute_select()`: btree_search() 호출, row_deserialize()로 Row 복원
3. ✅ `execute_update()`: btree_update() 구현 및 호출
4. ✅ `execute_delete()`: btree_delete() 호출 (이미 key만 필요)

### 3.5 Phase 5: 테스트 및 검증
1. ✅ B-tree 단위 테스트 수정 (test_btree.c)
2. ✅ Executor 통합 테스트 수정 (test_executor.c)
3. ✅ 메모리 누수 검증 (valgrind)
4. ✅ Edge case 테스트 (큰 TEXT, 여러 컬럼, split 시나리오)

## 4. 마이그레이션 전략

### 4.1 하위 호환성
- 기존 데이터베이스 파일은 호환되지 않음 (구조 변경)
- Phase 2에서 파일 포맷 버전 관리 추가 예정

### 4.2 점진적 구현
1. B-tree layer만 먼저 변경 및 테스트
2. Executor와 통합
3. End-to-end 테스트

## 5. 예상 영향

### 5.1 성능
- **Insert**: 가변 크기로 인해 cell 복사 비용 증가 (payload 크기에 비례)
- **Search**: payload 복사 비용 추가 (payload 크기에 비례)
- **Split**: 가변 크기 cell 재배치로 인한 복잡도 증가

### 5.2 공간 효율성
- **장점**: 작은 row는 적은 공간 차지 (이전에는 항상 16 bytes 사용)
- **단점**: 큰 row는 한 페이지에 적은 수의 cell만 저장 가능

### 5.3 코드 복잡도
- Cell 크기 계산 로직 추가
- Split 로직 복잡도 증가
- 메모리 관리 복잡도 증가 (payload 할당/해제)

## 6. 제약사항 및 한계

### 6.1 현재 제약사항
- **한 cell이 한 page를 넘을 수 없음**: payload_size <= 4064 bytes
- **MAX_TEXT_LENGTH = 4000**: 한 TEXT 컬럼은 4000 bytes 제한

### 6.2 향후 개선 방향 (Phase 3+)
- **Overflow pages**: 큰 payload를 여러 페이지에 분산 저장
- **Compression**: TEXT 컬럼 압축 지원
- **Variable-length encoding**: 작은 INTEGER는 8 bytes 미만으로 인코딩

## 7. 구현 체크리스트

### 기본 구조 변경
- [x] common.h: MAX_TEXT_LENGTH 변경 (4096 → 4000)
- [x] btree.h: BTreeValue 타입 제거
- [x] btree.h: LeafCell 구조 변경 (가변 길이)
- [x] btree.h: LEAF_CELL_SIZE 매크로 수정
- [x] btree.h: 함수 시그니처 변경

### B-tree 함수 수정
- [x] btree_insert() 구현 (가변 길이 payload)
- [x] btree_search() 구현 (payload 반환)
- [x] btree_delete() 구현 (간단한 cell pointer shift)
- [x] split_root_leaf() 수정 (TempCell 사용)
- [x] split_non_root_leaf() 수정 (TempCell 사용)
- [x] cursor_create() 개선 (empty leaf 건너뛰기)
- [x] cursor_get_value() 수정 (payload 반환)

### Executor 통합
- [x] execute_insert() 수정 (row serialize 및 저장)
- [x] execute_insert() root_page 동기화 추가
- [x] execute_select() 수정 (row deserialize 및 반환)
- [ ] execute_update() 구현 (P2.17 예정)
- [ ] execute_delete() 구현 (P2.18 예정)

### 테스트
- [x] test_btree.c 수정
- [x] test_executor.c 수정
- [x] 메모리 누수 검증 (valgrind)
- [x] Edge case 테스트

### 문서화
- [x] 구현 문서 작성 (docs/phase2/P2.13-P2.16-Variable-Length-Storage.md)
- [ ] Git commit 및 tag (진행 중)

### 최신 구현 상태 (2026-01-17)
- ✅ Variable-length cell storage 완전 구현
- ✅ INSERT/SELECT 실제 데이터 저장/검색
- ✅ btree_delete() 기본 구현 (rebalancing 없음)
- ✅ Empty leaf 자동 건너뛰기
- ✅ Root page 동기화
- ⏳ UPDATE/DELETE executor는 P2.17-P2.18에서 구현 예정

## 8. 참고 자료

- **SQLite Overflow Pages**: https://www.sqlite.org/fileformat2.html#overflow
- **PostgreSQL TOAST**: https://www.postgresql.org/docs/current/storage-toast.html
- **B-tree Split Algorithm**: Cormen et al., "Introduction to Algorithms", Chapter 18
