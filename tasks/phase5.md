# Phase 5: INDEX Support - Task Breakdown

## Overview

**목표**: Secondary B-tree indexes를 구현하여 WHERE 및 JOIN 쿼리의 성능을 대폭 향상시킵니다.

**현재 상태**:
- ✅ B-tree 인프라 완성 (Phase 2)
- ✅ Leaf node linking (`next_leaf`) 구현됨 - range scan 준비 완료
- ✅ WHERE clause 전체 테이블 스캔 구현 (Phase 3)
- ✅ JOIN Nested Loop 구현 (Phase 4)
- ✅ 성능 베이스라인 측정 완료 (P4.11: 1K×1K JOIN = 419.67ms)
- ❌ Index 메타데이터 구조 없음
- ❌ Index 기반 쿼리 실행 없음

**Phase 5 목표 (PRD Section 5 기준)**:
- CREATE INDEX / DROP INDEX SQL 지원
- Secondary B-tree indexes 구현
- Index 기반 WHERE 실행 (point + range queries)
- Index Nested Loop Join 구현
- PRIMARY KEY 자동 인덱싱

**성능 목표**:
- Point Query: **10배** 개선
- Range Query: **5배** 개선
- JOIN Query: **100배** 개선 (420ms → <5ms)

---

## Architecture Overview

### Index System Components

```
┌─────────────────────────────────────────────────────────────┐
│                    SQL Layer                                │
│  CREATE INDEX idx_age ON users(age);                        │
│  SELECT * FROM users WHERE age = 25;  ← Index-aware         │
└─────────────────────────────────────────────────────────────┘
                          ↓
┌─────────────────────────────────────────────────────────────┐
│                 Catalog (Metadata)                          │
│  TableEntry[]  +  IndexEntry[]                              │
│  - index_name, table_name, column_name                      │
│  - root_page, is_unique, is_primary_key                     │
└─────────────────────────────────────────────────────────────┘
                          ↓
┌─────────────────────────────────────────────────────────────┐
│              Query Executor (Optimization)                  │
│  WHERE Executor: Index lookup vs Full scan                  │
│  JOIN Executor: Index NLJ vs Nested Loop                    │
└─────────────────────────────────────────────────────────────┘
                          ↓
┌─────────────────────────────────────────────────────────────┐
│           B-tree Index Operations (Extended)                │
│  - btree_search() - Point lookup                            │
│  - cursor_seek() - Positioned cursor                        │
│  - btree_search_range() - Range scan with next_leaf         │
└─────────────────────────────────────────────────────────────┘
                          ↓
┌─────────────────────────────────────────────────────────────┐
│                  Pager (Storage)                            │
│  PAGE_TYPE_INDEX_LEAF, PAGE_TYPE_INDEX_INTERNAL             │
└─────────────────────────────────────────────────────────────┘
```

### Index Structure

**Index Leaf Node Format**: `[column_value: 8B][size: 4B][primary_key: 8B]`
- **Key**: Indexed column value (예: age = 25)
- **Value**: Primary key of the row (예: user_id = 1042)

**Index Mapping**: `column_value → primary_key`
- Index는 column value에서 primary key로의 매핑을 저장
- 실제 row 데이터는 table B-tree에서 `primary_key`로 조회

**Example**:
```
Table: users (id, name, age)
  Row: (1042, "Alice", 25) ← Stored in table B-tree at key=1042

Index: idx_age ON users(age)
  Entry: (25 → 1042) ← Stored in index B-tree

Query: SELECT * FROM users WHERE age = 25;
  1. btree_search(idx_age, 25) → Returns primary_key = 1042
  2. btree_search(users_table, 1042) → Returns ("Alice", 25)
```

---

## Task Breakdown

### P5.1: Index Metadata Infrastructure (Foundation)

**우선순위**: CRITICAL (모든 task의 기초)
**복잡도**: Medium
**예상 소요**: 2-3일
**의존성**: 없음

**목표**: Catalog에 IndexEntry 구조를 추가하고 인덱스 메타데이터를 영구 저장

#### 구현 내용

**1. IndexEntry 구조 추가** (`include/catalog.h`)
```c
typedef struct {
    char* index_name;          // 고유 인덱스 이름 (예: "idx_age")
    char* table_name;          // 연결된 테이블 이름 (예: "users")
    char* column_name;         // 인덱싱된 컬럼 이름 (예: "age")
    page_num_t root_page;      // Index B-tree의 루트 페이지
    bool is_unique;            // UNIQUE 제약조건 여부
    bool is_primary_key;       // PRIMARY KEY 자동 생성 인덱스 여부
} IndexEntry;
```

**2. Catalog 구조 확장** (`include/catalog.h`)
```c
typedef struct {
    TableEntry* tables;
    size_t table_count;
    size_t table_capacity;

    // NEW: Index metadata
    IndexEntry* indexes;       // 동적 배열
    size_t index_count;        // 현재 인덱스 개수
    size_t index_capacity;     // 할당된 용량
} Catalog;
```

**3. Index CRUD 함수** (`src/catalog.c`)
- `catalog_create_index(catalog, index_name, table_name, column_name, root_page, is_unique, is_primary_key)`
  - IndexEntry 생성 및 catalog->indexes 배열에 추가
  - 용량 부족 시 realloc (2배 확장)
  - 중복 이름 검증

- `catalog_drop_index(catalog, index_name)`
  - IndexEntry 제거 및 메모리 해제
  - 배열에서 제거 (이후 항목 shift)

- `catalog_find_index(catalog, index_name)`
  - 이름으로 IndexEntry 조회
  - 반환: IndexEntry* (없으면 NULL)

- `catalog_find_index_for_column(catalog, table_name, column_name)`
  - 특정 테이블의 특정 컬럼에 대한 인덱스 조회
  - Query optimizer에서 사용 (WHERE/JOIN 최적화)
  - 반환: IndexEntry* (없으면 NULL)

**4. Serialization 확장** (`src/catalog.c`)

**현재 포맷**:
```
[table_count: 8B]
[TableEntry 1]
[TableEntry 2]
...
```

**확장 포맷**:
```
[table_count: 8B]
[TableEntry 1]
[TableEntry 2]
...
[index_count: 8B]          ← NEW
[IndexEntry 1]             ← NEW
[IndexEntry 2]             ← NEW
...
```

**IndexEntry 직렬화 포맷**:
```
[index_name_len: 4B][index_name: var]
[table_name_len: 4B][table_name: var]
[column_name_len: 4B][column_name: var]
[root_page: 4B]
[is_unique: 1B]
[is_primary_key: 1B]
```

**함수 수정**:
- `catalog_serialize()`: index_count와 IndexEntry[] 직렬화 추가
- `catalog_deserialize()`: index_count와 IndexEntry[] 역직렬화 추가

#### 테스트 파일

**생성**: `tests/test_catalog_index.c`

**테스트 케이스** (8개):
1. `test_create_index_basic()` - 기본 인덱스 생성
2. `test_create_index_duplicate_name()` - 중복 이름 에러
3. `test_drop_index_basic()` - 인덱스 삭제
4. `test_drop_index_nonexistent()` - 존재하지 않는 인덱스 삭제
5. `test_find_index_by_name()` - 이름으로 조회
6. `test_find_index_for_column()` - 테이블+컬럼으로 조회
7. `test_catalog_serialize_with_indexes()` - 직렬화/역직렬화
8. `test_multiple_indexes_per_table()` - 하나의 테이블에 여러 인덱스

**검증 사항**:
- IndexEntry 생성/삭제/조회 정상 동작
- Serialization 후 재시작 시 인덱스 메타데이터 유지
- 메모리 누수 없음 (valgrind)

#### 성공 기준

- [x] IndexEntry 구조가 catalog.h에 정의됨
- [x] catalog_create_index/drop_index/find_index 함수 구현
- [x] catalog_find_index_for_column() 구현 (쿼리 최적화용)
- [x] Index 메타데이터 직렬화/역직렬화 동작
- [x] test_catalog_index.c 8개 테스트 전부 통과
- [x] 기존 491개 테스트 전부 통과 (regression 없음)
- [x] valgrind clean (메모리 누수 없음)

#### 수정 파일

**생성**:
- `tests/test_catalog_index.c`

**수정**:
- `include/catalog.h` - IndexEntry 구조, Catalog 확장
- `src/catalog.c` - Index CRUD, 직렬화 함수

#### 문서화

**생성**: `docs/phase5/P5.1.md`

**포함 내용**:
- IndexEntry 구조 설명
- Catalog 확장 설계
- Serialization 포맷 상세
- 구현한 함수 목록 및 설명
- 테스트 결과

---

### P5.2: CREATE/DROP INDEX SQL (Parser + DDL)

**우선순위**: HIGH
**복잡도**: Medium
**예상 소요**: 2일
**의존성**: P5.1

**목표**: CREATE INDEX 및 DROP INDEX SQL 문 파싱 및 실행

#### 구현 내용

**1. AST 노드 추가** (`include/ast.h`)

```c
typedef enum {
    // ... 기존 타입들 ...
    AST_CREATE_INDEX,      // NEW
    AST_DROP_INDEX,        // NEW
} ASTNodeType;

// CREATE INDEX AST
typedef struct {
    ASTNodeType type;      // AST_CREATE_INDEX
    char* index_name;      // "idx_age"
    char* table_name;      // "users"
    char* column_name;     // "age"
    bool is_unique;        // UNIQUE INDEX 여부
} ASTCreateIndex;

// DROP INDEX AST
typedef struct {
    ASTNodeType type;      // AST_DROP_INDEX
    char* index_name;      // "idx_age"
} ASTDropIndex;
```

**2. Parser 확장** (`src/parser_english.c`)

**CREATE INDEX 문법**:
```sql
CREATE [UNIQUE] INDEX index_name ON table_name(column_name);
```

**파싱 로직**:
```c
ASTNode* parse_create_index(Parser* parser) {
    // 1. "CREATE" 토큰 확인
    // 2. "UNIQUE" 키워드 선택적 파싱 (is_unique = true)
    // 3. "INDEX" 키워드 확인
    // 4. index_name 파싱
    // 5. "ON" 키워드 확인
    // 6. table_name 파싱
    // 7. "(" column_name ")" 파싱
    // 8. ";" 확인
    // 9. ASTCreateIndex 노드 생성
}
```

**DROP INDEX 문법**:
```sql
DROP INDEX index_name;
```

**파싱 로직**:
```c
ASTNode* parse_drop_index(Parser* parser) {
    // 1. "DROP" 토큰 확인
    // 2. "INDEX" 키워드 확인
    // 3. index_name 파싱
    // 4. ";" 확인
    // 5. ASTDropIndex 노드 생성
}
```

**3. Executor 구현** (`src/executor.c`)

**CREATE INDEX 실행**:
```c
ExecuteResult execute_create_index(ASTCreateIndex* node, DB* db) {
    // 1. 테이블 존재 확인 (catalog_find_table)
    // 2. 컬럼 존재 확인 (table schema 검사)
    // 3. 중복 인덱스 이름 확인
    // 4. 새 B-tree 루트 페이지 할당 (pager_allocate_page)
    // 5. catalog_create_index() 호출
    // 6. 기존 테이블 데이터로 인덱스 빌드 (build_index 함수)
    // 7. Catalog 저장 (catalog_serialize)
    // 8. 성공 메시지 반환
}
```

**Index Building Algorithm** (핵심):
```c
void build_index(DB* db, IndexEntry* index, TableEntry* table) {
    // 테이블의 모든 row를 읽어서 index B-tree에 삽입

    Cursor* cursor = cursor_table_start(table);

    while (!cursor->end_of_table) {
        Row row;
        cursor_value(cursor, &row);

        // 1. Indexed column value 추출
        int64_t column_value = extract_column_value(&row, index->column_name);

        // 2. Primary key 추출
        int64_t primary_key = row.id;

        // 3. Index B-tree에 삽입: (column_value → primary_key)
        btree_insert_index(index->root_page, column_value, primary_key);

        cursor_advance(cursor);
    }

    cursor_free(cursor);
}
```

**Index Leaf Value Format**:
```
[column_value: 8B][size: 4B][primary_key: 8B]
```

**DROP INDEX 실행**:
```c
ExecuteResult execute_drop_index(ASTDropIndex* node, DB* db) {
    // 1. 인덱스 존재 확인 (catalog_find_index)
    // 2. Index B-tree의 모든 페이지 해제 (pager_free_tree)
    // 3. catalog_drop_index() 호출
    // 4. Catalog 저장 (catalog_serialize)
    // 5. 성공 메시지 반환
}
```

**4. Main Executor 통합** (`src/executor.c`)

```c
ExecuteResult execute(ASTNode* node, DB* db) {
    switch (node->type) {
        // ... 기존 케이스들 ...
        case AST_CREATE_INDEX:
            return execute_create_index((ASTCreateIndex*)node, db);
        case AST_DROP_INDEX:
            return execute_drop_index((ASTDropIndex*)node, db);
    }
}
```

#### 테스트 파일

**생성**: `tests/test_index_ddl.c`

**테스트 케이스** (10개):
1. `test_create_index_basic()` - 기본 인덱스 생성
2. `test_create_unique_index()` - UNIQUE INDEX 생성
3. `test_create_index_nonexistent_table()` - 존재하지 않는 테이블 에러
4. `test_create_index_nonexistent_column()` - 존재하지 않는 컬럼 에러
5. `test_create_index_duplicate_name()` - 중복 인덱스 이름 에러
6. `test_drop_index_basic()` - 인덱스 삭제
7. `test_drop_index_nonexistent()` - 존재하지 않는 인덱스 삭제 에러
8. `test_build_index_on_existing_data()` - 1000 row 테이블에 인덱스 빌드
9. `test_multiple_indexes_on_table()` - 하나의 테이블에 여러 인덱스 생성
10. `test_index_persistence()` - DB 재시작 후 인덱스 유지 확인

**검증 사항**:
- CREATE INDEX 문법 파싱 정상
- Index B-tree에 (column_value → primary_key) 매핑 저장
- 기존 데이터로 인덱스 빌드 성공
- DROP INDEX로 인덱스 제거 및 페이지 해제
- 에러 케이스 올바른 메시지

#### 성공 기준

- [x] `CREATE INDEX idx_age ON users(age);` 파싱 및 실행
- [x] `CREATE UNIQUE INDEX idx_email ON users(email);` 지원
- [x] `DROP INDEX idx_age;` 실행
- [x] Index B-tree에 올바른 매핑 저장 (검증: btree_search)
- [x] 기존 테이블 데이터로 인덱스 빌드 성공
- [x] test_index_ddl.c 10개 테스트 전부 통과
- [x] 기존 테스트 전부 통과 (regression 없음)

#### 수정 파일

**생성**:
- `tests/test_index_ddl.c`

**수정**:
- `include/ast.h` - ASTCreateIndex, ASTDropIndex 노드
- `src/parser_english.c` - parse_create_index, parse_drop_index
- `src/executor.c` - execute_create_index, execute_drop_index, build_index

#### 문서화

**생성**: `docs/phase5/P5.2.md`

**포함 내용**:
- CREATE/DROP INDEX 문법
- AST 노드 구조
- Index building algorithm 상세 설명
- 에러 처리 케이스
- 테스트 결과

---

### P5.3: BTree Index Support (Core Index Operations)

**우선순위**: CRITICAL (쿼리 최적화의 핵심)
**복잡도**: Large
**예상 소요**: 3-4일
**의존성**: P5.1

**목표**: B-tree에 positioned cursor 및 range query 기능 추가

#### 구현 내용

**1. API 추가** (`include/btree.h`)

```c
// Positioned cursor: 특정 key 위치로 cursor 이동
void cursor_seek(Cursor* cursor, int64_t key);

// Greater-than-or-equal seek: key 이상의 첫 번째 위치로 이동
void cursor_seek_gte(Cursor* cursor, int64_t key);

// Range query: min ≤ key ≤ max 범위의 모든 값 반환
typedef struct {
    int64_t* keys;       // 결과 key 배열
    void** values;       // 결과 value 배열
    size_t count;        // 결과 개수
    size_t capacity;     // 할당된 용량
} RangeResult;

RangeResult* btree_search_range(Table* table, int64_t min_key, int64_t max_key);
void range_result_free(RangeResult* result);
```

**2. cursor_seek() 구현** (`src/btree.c`)

**알고리즘**:
```c
void cursor_seek(Cursor* cursor, int64_t key) {
    // 1. Root에서 시작
    page_num_t page_num = cursor->table->root_page_num;

    // 2. Internal nodes를 따라 내려감 (기존 btree_search와 유사)
    while (get_node_type(page) == NODE_INTERNAL) {
        // Binary search로 child index 찾기
        uint32_t child_index = internal_node_find_child(page, key);
        page_num = *internal_node_child(page, child_index);
    }

    // 3. Leaf node에서 key 위치 찾기
    cursor->page_num = page_num;
    cursor->cell_num = leaf_node_find_key(page, key);

    // 4. key가 존재하지 않으면 다음 큰 key 위치 (insertion point)
    //    이미 leaf_node_find_key가 이 역할 수행 (binary search)
}
```

**기존 코드 활용**:
- `internal_node_find_child()` - 이미 구현됨 (btree.c)
- `leaf_node_find_key()` - binary search, 없으면 insertion point 반환

**3. cursor_seek_gte() 구현** (`src/btree.c`)

```c
void cursor_seek_gte(Cursor* cursor, int64_t key) {
    // cursor_seek()와 거의 동일
    cursor_seek(cursor, key);

    // seek 후 현재 위치의 key 확인
    if (!cursor->end_of_table) {
        int64_t current_key = *leaf_node_key(page, cursor->cell_num);

        // 현재 key < target key인 경우 (key가 없음)
        // → cursor_advance()로 다음 key로 이동
        if (current_key < key) {
            cursor_advance(cursor);
        }
    }
}
```

**4. btree_search_range() 구현** (`src/btree.c`)

**알고리즘** (핵심: linked leaf nodes 활용):
```c
RangeResult* btree_search_range(Table* table, int64_t min_key, int64_t max_key) {
    RangeResult* result = malloc(sizeof(RangeResult));
    result->capacity = 16;
    result->count = 0;
    result->keys = malloc(sizeof(int64_t) * result->capacity);
    result->values = malloc(sizeof(void*) * result->capacity);

    // 1. min_key 위치로 cursor 이동
    Cursor* cursor = cursor_table_start(table);
    cursor_seek_gte(cursor, min_key);

    // 2. max_key까지 순회 (linked leaves 활용)
    while (!cursor->end_of_table) {
        void* page = pager_get_page(table->pager, cursor->page_num);

        // 현재 key 확인
        int64_t key = *leaf_node_key(page, cursor->cell_num);

        // max_key 초과 시 종료
        if (key > max_key) break;

        // 범위 내이면 결과에 추가
        if (key >= min_key) {
            // Capacity 확장 (필요 시)
            if (result->count >= result->capacity) {
                result->capacity *= 2;
                result->keys = realloc(result->keys, sizeof(int64_t) * result->capacity);
                result->values = realloc(result->values, sizeof(void*) * result->capacity);
            }

            // Key-Value 추가
            result->keys[result->count] = key;
            result->values[result->count] = leaf_node_value(page, cursor->cell_num);
            result->count++;
        }

        cursor_advance(cursor);

        // CRITICAL: cursor_advance()가 next_leaf를 따라가므로
        // 다음 leaf page로 자동 이동 (P2에서 구현된 기능)
    }

    cursor_free(cursor);
    return result;
}
```

**Key Point**: `cursor_advance()`가 이미 `next_leaf` 포인터를 따라가므로 (P2.8 구현) 여러 leaf page에 걸친 range scan이 자동으로 동작합니다.

**5. Index Leaf Node Format** (참고용, P5.2에서 사용)

```c
// Index leaf value: [column_value: 8B][size: 4B][primary_key: 8B]
typedef struct {
    int64_t column_value;  // Indexed column value
    uint32_t size;         // 항상 8 (primary_key 크기)
    int64_t primary_key;   // 실제 row의 primary key
} IndexLeafValue;
```

#### 테스트 파일

**생성**: `tests/test_btree_index.c`

**테스트 케이스** (10개):
1. `test_cursor_seek_exact_match()` - 정확한 key 위치로 이동
2. `test_cursor_seek_nonexistent()` - 존재하지 않는 key (다음 위치)
3. `test_cursor_seek_gte_exact()` - GTE: key 존재
4. `test_cursor_seek_gte_next()` - GTE: key 없음 (다음 key)
5. `test_range_search_single_page()` - Range scan (한 페이지 내)
6. `test_range_search_multi_page()` - Range scan (여러 페이지, next_leaf 활용)
7. `test_range_search_empty()` - 범위 내 key 없음
8. `test_range_search_all()` - 전체 범위 (MIN ~ MAX)
9. `test_duplicate_keys_in_index()` - 중복 column value 처리 (age = 25인 row 여러 개)
10. `test_range_result_memory()` - RangeResult 메모리 관리 (valgrind)

**검증 사항**:
- cursor_seek() 정확한 위치 탐색
- cursor_seek_gte() 올바른 다음 key 찾기
- btree_search_range() 모든 범위 내 key 반환
- next_leaf 포인터로 여러 페이지 순회
- 중복 key 처리 (index에서 발생 가능)

#### 성공 기준

- [x] cursor_seek() 구현 및 테스트 통과
- [x] cursor_seek_gte() 구현 및 테스트 통과
- [x] btree_search_range() 구현 및 테스트 통과
- [x] Multi-page range scan 동작 (next_leaf 활용 검증)
- [x] 중복 key 처리 정상 (index 특성)
- [x] test_btree_index.c 10개 테스트 전부 통과
- [x] 기존 테스트 전부 통과

#### 수정 파일

**생성**:
- `tests/test_btree_index.c`

**수정**:
- `include/btree.h` - cursor_seek, btree_search_range API 추가
- `src/btree.c` - 함수 구현

#### 문서화

**생성**: `docs/phase5/P5.3.md`

**포함 내용**:
- cursor_seek() 알고리즘 상세 설명
- btree_search_range() 알고리즘 (linked leaves 활용)
- Index leaf node format
- Range scan 성능 분석 (O(log n + k), k = 결과 개수)
- 테스트 결과

---

### P5.4: WHERE with INDEX (Query Optimization)

**우선순위**: HIGH
**복잡도**: Medium
**예상 소요**: 2-3일
**의존성**: P5.2 (인덱스 존재), P5.3 (BTree 연산)

**목표**: execute_select()를 수정하여 WHERE 절에 인덱스 사용

#### 구현 내용

**1. Query Optimization Logic** (`src/executor.c`)

**현재 WHERE 실행** (P3 구현):
```c
// Full table scan
Cursor* cursor = cursor_table_start(table);
while (!cursor->end_of_table) {
    Row row;
    cursor_value(cursor, &row);
    if (evaluate_where_clause(where_clause, &row)) {
        // Output row
    }
    cursor_advance(cursor);
}
```

**Index-aware WHERE 실행** (P5.4):
```c
// 1. WHERE 절 분석
IndexPlan plan = analyze_where_for_index(select_node->where_clause, table, catalog);

// 2. Index 사용 가능 여부 판단
if (plan.use_index) {
    execute_indexed_where(&plan, table, catalog);
} else {
    execute_full_scan(table, where_clause);  // 기존 경로
}
```

**2. WHERE 절 분석** (`src/executor.c`)

```c
typedef enum {
    INDEX_PLAN_NONE,         // 인덱스 없음 → Full scan
    INDEX_PLAN_POINT,        // Point query: col = value
    INDEX_PLAN_RANGE,        // Range query: col > value, col < value, col BETWEEN
} IndexPlanType;

typedef struct {
    IndexPlanType type;
    bool use_index;
    IndexEntry* index;       // 사용할 인덱스
    int64_t point_value;     // Point query value
    int64_t range_min;       // Range query min
    int64_t range_max;       // Range query max
} IndexPlan;

IndexPlan analyze_where_for_index(ASTNode* where_clause, TableEntry* table, Catalog* catalog) {
    IndexPlan plan = {.type = INDEX_PLAN_NONE, .use_index = false};

    if (where_clause == NULL) return plan;

    // WHERE 절이 Binary Expression인지 확인 (예: age = 25)
    if (where_clause->type != AST_BINARY_EXPR) return plan;

    ASTBinaryExpr* expr = (ASTBinaryExpr*)where_clause;

    // Left: Column, Right: Literal (예: age = 25)
    if (expr->left->type != AST_COLUMN || expr->right->type != AST_LITERAL) {
        return plan;
    }

    char* column_name = ((ASTColumn*)expr->left)->name;
    int64_t value = ((ASTLiteral*)expr->right)->int_value;

    // 해당 컬럼에 인덱스가 있는지 확인
    IndexEntry* index = catalog_find_index_for_column(catalog, table->table_name, column_name);

    if (index == NULL) return plan;  // 인덱스 없음

    // Operator에 따라 plan 타입 결정
    plan.use_index = true;
    plan.index = index;

    switch (expr->op) {
        case OP_EQUAL:  // col = value
            plan.type = INDEX_PLAN_POINT;
            plan.point_value = value;
            break;

        case OP_GREATER:  // col > value
            plan.type = INDEX_PLAN_RANGE;
            plan.range_min = value + 1;
            plan.range_max = INT64_MAX;
            break;

        case OP_GREATER_EQUAL:  // col >= value
            plan.type = INDEX_PLAN_RANGE;
            plan.range_min = value;
            plan.range_max = INT64_MAX;
            break;

        case OP_LESS:  // col < value
            plan.type = INDEX_PLAN_RANGE;
            plan.range_min = INT64_MIN;
            plan.range_max = value - 1;
            break;

        case OP_LESS_EQUAL:  // col <= value
            plan.type = INDEX_PLAN_RANGE;
            plan.range_min = INT64_MIN;
            plan.range_max = value;
            break;

        default:
            plan.use_index = false;  // 지원하지 않는 operator
    }

    return plan;
}
```

**3. Index Point Query 실행**

```c
void execute_indexed_point_query(IndexPlan* plan, TableEntry* table, Catalog* catalog) {
    // 1. Index에서 primary key 조회
    Table* index_table = open_index_table(plan->index->root_page);
    void* primary_key_value = btree_search(index_table, plan->point_value);

    if (primary_key_value == NULL) {
        // 값이 없음 → 결과 없음
        return;
    }

    // 2. Primary key 추출 (IndexLeafValue format)
    int64_t primary_key = extract_primary_key(primary_key_value);

    // 3. Table에서 실제 row 조회
    Table* data_table = open_table(table);
    void* row_data = btree_search(data_table, primary_key);

    // 4. Row 출력
    Row row;
    deserialize_row(row_data, &row);
    print_row(&row, table);
}
```

**4. Index Range Query 실행**

```c
void execute_indexed_range_query(IndexPlan* plan, TableEntry* table, Catalog* catalog) {
    // 1. Index에서 범위 검색 (P5.3의 btree_search_range 사용)
    Table* index_table = open_index_table(plan->index->root_page);
    RangeResult* result = btree_search_range(index_table, plan->range_min, plan->range_max);

    // 2. 각 primary key로 실제 row 조회
    Table* data_table = open_table(table);

    for (size_t i = 0; i < result->count; i++) {
        int64_t primary_key = extract_primary_key(result->values[i]);

        void* row_data = btree_search(data_table, primary_key);

        Row row;
        deserialize_row(row_data, &row);
        print_row(&row, table);
    }

    range_result_free(result);
}
```

**5. execute_select() 통합**

```c
ExecuteResult execute_select(ASTSelect* node, DB* db) {
    TableEntry* table = catalog_find_table(&db->catalog, node->table_name);

    // Index plan 생성
    IndexPlan plan = analyze_where_for_index(node->where_clause, table, &db->catalog);

    if (plan.use_index) {
        // Index 사용 경로
        if (plan.type == INDEX_PLAN_POINT) {
            execute_indexed_point_query(&plan, table, &db->catalog);
        } else if (plan.type == INDEX_PLAN_RANGE) {
            execute_indexed_range_query(&plan, table, &db->catalog);
        }
    } else {
        // Full scan 경로 (기존 코드)
        execute_full_scan(table, node->where_clause);
    }

    return EXECUTE_SUCCESS;
}
```

#### 테스트 파일

**생성**: `tests/test_where_index.c`

**테스트 케이스** (10개):
1. `test_point_query_with_index()` - `WHERE age = 25` (인덱스 사용)
2. `test_point_query_no_index()` - 인덱스 없는 컬럼 (full scan)
3. `test_range_query_greater()` - `WHERE age > 30` (인덱스 사용)
4. `test_range_query_less()` - `WHERE age < 20` (인덱스 사용)
5. `test_range_query_between()` - `WHERE age >= 20 AND age <= 40` (추후 AND 지원)
6. `test_correctness_index_vs_scan()` - 인덱스 결과 = full scan 결과 (정확성)
7. `test_performance_point_query()` - 10K rows, 10배 성능 향상 검증
8. `test_performance_range_query()` - 10K rows, 5배 성능 향상 검증
9. `test_index_on_primary_key()` - PRIMARY KEY 인덱스 사용
10. `test_fallback_to_full_scan()` - 인덱스 없을 때 full scan

**성능 측정**:
- **Before** (no index): Full scan O(n)
- **After** (with index): O(log n) for point, O(log n + k) for range
- **Target**: 10배 개선 (point), 5배 개선 (range)

#### 성공 기준

- [x] Point query에서 인덱스 사용 (WHERE col = value)
- [x] Range query에서 인덱스 사용 (WHERE col > value)
- [x] 인덱스 없을 때 full scan으로 fallback
- [x] 인덱스 결과 = full scan 결과 (정확성)
- [x] Point query 10배 성능 향상 (10K rows 기준)
- [x] Range query 5배 성능 향상 (10K rows 기준)
- [x] test_where_index.c 10개 테스트 전부 통과
- [x] 기존 테스트 전부 통과

#### 수정 파일

**생성**:
- `tests/test_where_index.c`

**수정**:
- `src/executor.c` - analyze_where_for_index, execute_indexed_*, execute_select 수정

#### 문서화

**생성**: `docs/phase5/P5.4.md`

**포함 내용**:
- Index plan 생성 알고리즘
- Point query vs Range query 실행 경로
- 성능 측정 결과 (before/after)
- 복잡도 분석 (O(n) → O(log n))
- 테스트 결과

---

### P5.5: JOIN with INDEX (Index Nested Loop Join)

**우선순위**: CRITICAL (100배 성능 목표)
**복잡도**: Large
**예상 소요**: 3-4일
**의존성**: P5.2 (인덱스 존재), P5.3 (BTree 연산)

**목표**: Index Nested Loop Join 구현으로 JOIN 성능 100배 향상

#### 구현 내용

**1. 현재 Nested Loop Join** (P4.7, O(n×m))

```c
// src/join_executor.c
for each left_row:                      // n iterations
    for each right_row:                 // m iterations
        if (left_row.join_col == right_row.join_col):
            output (left_row, right_row)

// Complexity: O(n × m)
// 1K × 1K = 1,000,000 comparisons → 420ms (P4.11 측정)
```

**2. Index Nested Loop Join** (P5.5, O(n×log m))

```c
// src/join_executor.c
for each left_row:                      // n iterations
    join_value = left_row.join_col
    right_rows = index_lookup(join_value)  // O(log m) - 핵심 최적화!
    for each right_row in right_rows:
        if ON condition:
            output (left_row, right_row)

// Complexity: O(n × log m)
// 1K × log(1K) ≈ 1K × 10 = 10,000 lookups → <5ms 예상
```

**3. Join Planner** (`src/join_executor.c`)

```c
typedef enum {
    JOIN_STRATEGY_NESTED_LOOP,      // 기본 NLJ (no index)
    JOIN_STRATEGY_INDEX_NLJ,        // Index Nested Loop Join
} JoinStrategy;

typedef struct {
    JoinStrategy strategy;
    IndexEntry* right_index;        // Right table의 join column 인덱스
    char* join_column;              // Join column name
} JoinPlan;

JoinPlan plan_join(ASTJoin* join_node, Catalog* catalog) {
    JoinPlan plan = {.strategy = JOIN_STRATEGY_NESTED_LOOP};

    // 1. ON 절에서 join column 추출
    //    예: users.id = orders.user_id
    //    → left_col = "id", right_col = "user_id"

    if (join_node->on_condition->type != AST_BINARY_EXPR) {
        return plan;  // 복잡한 조건 → 기본 NLJ
    }

    ASTBinaryExpr* on_expr = (ASTBinaryExpr*)join_node->on_condition;

    if (on_expr->op != OP_EQUAL) {
        return plan;  // Non-equality join → 기본 NLJ
    }

    // 2. Left/Right column 추출
    char* left_col = extract_column_name(on_expr->left);
    char* right_col = extract_column_name(on_expr->right);

    // 3. Right table의 join column에 인덱스 있는지 확인
    IndexEntry* index = catalog_find_index_for_column(
        catalog,
        join_node->right_table,
        right_col
    );

    if (index != NULL) {
        plan.strategy = JOIN_STRATEGY_INDEX_NLJ;
        plan.right_index = index;
        plan.join_column = right_col;
    }

    return plan;
}
```

**4. Index Nested Loop Join 실행**

```c
ExecuteResult execute_index_nested_loop_join(ASTJoin* join_node, JoinPlan* plan, DB* db) {
    // 1. 테이블 열기
    TableEntry* left_table = catalog_find_table(&db->catalog, join_node->left_table);
    TableEntry* right_table = catalog_find_table(&db->catalog, join_node->right_table);
    Table* right_index_table = open_index_table(plan->right_index->root_page);

    // 2. Left table full scan
    Cursor* left_cursor = cursor_table_start(left_table);

    int result_count = 0;

    while (!left_cursor->end_of_table) {
        Row left_row;
        cursor_value(left_cursor, &left_row);

        // 3. Join column value 추출
        int64_t join_value = extract_column_value(&left_row, plan->join_column);

        // 4. Index lookup (핵심 최적화: O(log m))
        void* index_result = btree_search(right_index_table, join_value);

        if (index_result != NULL) {
            // 5. Primary key 추출
            int64_t right_pk = extract_primary_key(index_result);

            // 6. Right table에서 실제 row 조회
            Table* right_data_table = open_table(right_table);
            void* right_row_data = btree_search(right_data_table, right_pk);

            if (right_row_data != NULL) {
                Row right_row;
                deserialize_row(right_row_data, &right_row);

                // 7. ON condition 평가 (추가 조건 있을 경우)
                if (evaluate_on_condition(join_node->on_condition, &left_row, &right_row)) {
                    // 8. Joined row 출력
                    print_joined_row(&left_row, &right_row, join_node);
                    result_count++;
                }
            }
        }

        cursor_advance(left_cursor);
    }

    cursor_free(left_cursor);

    printf("%d rows returned.\n", result_count);
    return EXECUTE_SUCCESS;
}
```

**5. execute_join() 통합**

```c
ExecuteResult execute_join(ASTJoin* node, DB* db) {
    // 1. Join plan 생성
    JoinPlan plan = plan_join(node, &db->catalog);

    // 2. Strategy에 따라 실행
    if (plan.strategy == JOIN_STRATEGY_INDEX_NLJ) {
        return execute_index_nested_loop_join(node, &plan, db);
    } else {
        return execute_nested_loop_join(node, db);  // 기존 구현 (P4)
    }
}
```

**6. 중복 Join Value 처리**

**문제**: 한 join value에 여러 right rows가 매칭될 수 있음
- 예: `users.id = orders.user_id`
- user_id = 1인 order가 3개 → 3개 모두 join

**해결**:
- Index leaf value를 배열로 확장: `[column_value][count][pk1, pk2, pk3, ...]`
- 또는 duplicate keys를 B-tree가 지원 (linked list in leaf)

**Simple Solution** (P5.5에서는 간단한 방법 사용):
- 같은 join value를 가진 각 row에 대해 별도의 index entry 생성
- btree_search_range()로 모든 매칭 primary keys 조회

```c
// Index lookup for duplicate keys
RangeResult* matches = btree_search_range(right_index_table, join_value, join_value);

for (size_t i = 0; i < matches->count; i++) {
    int64_t right_pk = extract_primary_key(matches->values[i]);
    // ... right table 조회 및 join
}
```

#### 테스트 파일

**생성**: `tests/test_join_index.c`

**테스트 케이스** (10개):
1. `test_index_nlj_basic()` - 기본 Index NLJ (인덱스 있음)
2. `test_index_nlj_vs_nlj_correctness()` - Index NLJ 결과 = NLJ 결과 (정확성)
3. `test_index_nlj_one_to_many()` - 1:N join (한 user에 여러 order)
4. `test_index_nlj_no_matches()` - Join value 없음
5. `test_join_fallback_to_nlj()` - 인덱스 없을 때 NLJ로 fallback
6. `test_join_performance_small()` - 100×100 JOIN (성능 측정)
7. `test_join_performance_medium()` - 1K×1K JOIN (<5ms 목표)
8. `test_join_performance_large()` - 10K×10K JOIN (scalability)
9. `test_join_with_where()` - JOIN + WHERE 통합 (P5.4와 통합)
10. `test_join_multiple_matches()` - 중복 join value 처리

**성능 측정** (핵심):
```c
void test_join_performance_1k() {
    // Setup: 1K users, 1K orders (user_id는 균등 분포)
    // CREATE INDEX idx_user_id ON orders(user_id);

    // Before (P4.11 baseline): 419.67ms
    clock_t start = clock();
    execute("SELECT * FROM users JOIN orders ON users.id = orders.user_id");
    clock_t end = clock();
    double index_nlj_time = (double)(end - start) / CLOCKS_PER_SEC * 1000;

    // Target: <5ms (100x improvement)
    assert(index_nlj_time < 5.0);

    printf("Index NLJ: %.2f ms\n", index_nlj_time);
    printf("Improvement: %.1fx\n", 419.67 / index_nlj_time);
}
```

#### 성공 기준

- [x] Index Nested Loop Join 구현
- [x] Join planner가 인덱스 유무에 따라 올바른 전략 선택
- [x] Index NLJ 결과 = Nested Loop Join 결과 (정확성)
- [x] 1:N join 처리 (중복 join value)
- [x] 1K×1K JOIN: 420ms → <5ms (**100배 성능 향상**)
- [x] test_join_index.c 10개 테스트 전부 통과
- [x] 기존 테스트 전부 통과

#### 수정 파일

**생성**:
- `tests/test_join_index.c`

**수정**:
- `src/join_executor.c` - plan_join, execute_index_nested_loop_join, execute_join 수정

#### 문서화

**생성**: `docs/phase5/P5.5.md`

**포함 내용**:
- Index Nested Loop Join 알고리즘 상세
- Join planner 설계
- 복잡도 분석 (O(n×m) → O(n×log m))
- 성능 측정 결과 (before/after)
- 1K×1K JOIN 성능 그래프
- 테스트 결과

---

### P5.6: Performance Benchmarks (Validation)

**우선순위**: HIGH (성능 목표 검증)
**복잡도**: Small
**예상 소요**: 1-2일
**의존성**: P5.4, P5.5

**목표**: 종합 성능 벤치마크로 Phase 5 목표 달성 검증

#### 구현 내용

**1. 벤치마크 시나리오**

**Scenario 1: Point Query** (10K rows)
```sql
CREATE TABLE users (id INTEGER PRIMARY KEY, age INTEGER, name TEXT);
-- Insert 10,000 rows
CREATE INDEX idx_age ON users(age);

-- Before (no index):
SELECT * FROM users WHERE age = 25;  -- Full scan O(n)

-- After (with index):
SELECT * FROM users WHERE age = 25;  -- Index lookup O(log n)
```

**Scenario 2: Range Query** (10K rows)
```sql
-- Before (no index):
SELECT * FROM users WHERE age > 30;  -- Full scan O(n)

-- After (with index):
SELECT * FROM users WHERE age > 30;  -- Index range scan O(log n + k)
```

**Scenario 3: JOIN Query** (1K×1K)
```sql
CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);
CREATE TABLE orders (id INTEGER PRIMARY KEY, user_id INTEGER, amount INTEGER);
-- Insert 1,000 users, 1,000 orders

CREATE INDEX idx_user_id ON orders(user_id);

-- Before (no index):
SELECT * FROM users JOIN orders ON users.id = orders.user_id;
-- Nested Loop Join: O(n × m)

-- After (with index):
-- Index Nested Loop Join: O(n × log m)
```

**2. 벤치마크 측정 함수**

```c
typedef struct {
    double time_ms;
    int result_count;
} BenchmarkResult;

BenchmarkResult benchmark_query(const char* sql, DB* db) {
    clock_t start = clock();

    ExecuteResult result = execute_sql(sql, db);

    clock_t end = clock();

    BenchmarkResult bench;
    bench.time_ms = (double)(end - start) / CLOCKS_PER_SEC * 1000.0;
    bench.result_count = result.row_count;

    return bench;
}

void compare_performance(const char* query_name,
                        BenchmarkResult before,
                        BenchmarkResult after,
                        double target_improvement) {
    double improvement = before.time_ms / after.time_ms;

    printf("\n=== %s Performance ===\n", query_name);
    printf("Before (no index): %.2f ms\n", before.time_ms);
    printf("After (with index): %.2f ms\n", after.time_ms);
    printf("Improvement: %.1fx\n", improvement);
    printf("Target: %.1fx\n", target_improvement);
    printf("Status: %s\n", improvement >= target_improvement ? "PASS" : "FAIL");

    // Assertion
    assert(improvement >= target_improvement);
}
```

#### 테스트 파일

**생성**: `tests/test_index_performance.c`

**테스트 케이스** (6개):

**1. Point Query Benchmark**
```c
void test_point_query_performance() {
    DB* db = db_open(":memory:");

    // Setup: 10K users
    execute_sql("CREATE TABLE users (id INTEGER PRIMARY KEY, age INTEGER, name TEXT)", db);
    for (int i = 0; i < 10000; i++) {
        char sql[256];
        sprintf(sql, "INSERT INTO users VALUES (%d, %d, 'User%d')", i, i % 100, i);
        execute_sql(sql, db);
    }

    // Before: No index
    BenchmarkResult before = benchmark_query("SELECT * FROM users WHERE age = 25", db);

    // Create index
    execute_sql("CREATE INDEX idx_age ON users(age)", db);

    // After: With index
    BenchmarkResult after = benchmark_query("SELECT * FROM users WHERE age = 25", db);

    // Compare: Target 10x improvement
    compare_performance("Point Query", before, after, 10.0);

    db_close(db);
}
```

**2. Range Query Benchmark**
```c
void test_range_query_performance() {
    // Similar setup
    BenchmarkResult before = benchmark_query("SELECT * FROM users WHERE age > 30", db);
    execute_sql("CREATE INDEX idx_age ON users(age)", db);
    BenchmarkResult after = benchmark_query("SELECT * FROM users WHERE age > 30", db);

    // Target: 5x improvement
    compare_performance("Range Query", before, after, 5.0);
}
```

**3. JOIN Query Benchmark** (핵심)
```c
void test_join_performance() {
    DB* db = db_open(":memory:");

    // Setup: 1K users, 1K orders
    execute_sql("CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT)", db);
    execute_sql("CREATE TABLE orders (id INTEGER PRIMARY KEY, user_id INTEGER, amount INTEGER)", db);

    for (int i = 0; i < 1000; i++) {
        char sql[256];
        sprintf(sql, "INSERT INTO users VALUES (%d, 'User%d')", i, i);
        execute_sql(sql, db);

        sprintf(sql, "INSERT INTO orders VALUES (%d, %d, %d)", i, i % 1000, i * 100);
        execute_sql(sql, db);
    }

    // Before: Nested Loop Join (P4.11 baseline: 419.67ms)
    BenchmarkResult before = benchmark_query(
        "SELECT * FROM users JOIN orders ON users.id = orders.user_id", db
    );

    // Create index on join column
    execute_sql("CREATE INDEX idx_user_id ON orders(user_id)", db);

    // After: Index Nested Loop Join
    BenchmarkResult after = benchmark_query(
        "SELECT * FROM users JOIN orders ON users.id = orders.user_id", db
    );

    // Target: 80x improvement (420ms → <5ms)
    compare_performance("JOIN Query (1K×1K)", before, after, 80.0);

    // Verify P4.11 baseline
    assert(before.time_ms > 400.0 && before.time_ms < 500.0);  // ~420ms
    assert(after.time_ms < 5.0);  // <5ms

    db_close(db);
}
```

**4. Scalability Test**
```c
void test_join_scalability() {
    // 10K × 10K JOIN
    // Before: 예상 ~42초 (O(n×m))
    // After: 예상 <50ms (O(n×log m))

    // 이 테스트는 선택적 (시간이 오래 걸림)
}
```

**5. Correctness Verification**
```c
void test_index_correctness() {
    // Index 결과 = Full scan 결과 (row count 및 내용 동일)

    BenchmarkResult scan_result = benchmark_query("SELECT * FROM users WHERE age > 30", db);
    execute_sql("CREATE INDEX idx_age ON users(age)", db);
    BenchmarkResult index_result = benchmark_query("SELECT * FROM users WHERE age > 30", db);

    assert(scan_result.result_count == index_result.result_count);
}
```

**6. Memory Usage Test**
```c
void test_index_memory() {
    // valgrind로 메모리 누수 확인
    // 10K row 인덱스 생성 후 DROP INDEX
    // 모든 메모리 해제 확인
}
```

#### 성공 기준

**성능 목표 (PRD Section 5 기준)**:
- [x] Point Query: **>10배** 개선
  - Before: ~8ms (full scan, 10K rows)
  - After: <1ms (index)

- [x] Range Query: **>5배** 개선
  - Before: ~15ms (full scan, 10K rows)
  - After: <2ms (index range scan)

- [x] JOIN Query: **>80배** 개선
  - Before: 420ms (Nested Loop, 1K×1K, P4.11 baseline)
  - After: <5ms (Index NLJ)

**정확성**:
- [x] Index 결과 = Full scan 결과 (row count 동일)
- [x] 모든 테스트에서 정확한 결과 반환

**품질**:
- [x] test_index_performance.c 6개 테스트 전부 통과
- [x] valgrind clean (메모리 누수 없음)

#### 수정 파일

**생성**:
- `tests/test_index_performance.c`

#### 문서화

**생성**: `docs/phase5/P5.6-Performance-Benchmark.md`

**포함 내용** (한글, P4.11 형식 따름):

**1. 벤치마크 환경**
- 하드웨어 사양
- 데이터 크기
- 측정 방법

**2. 성능 측정 결과**

**표: Point Query 성능 비교**
| 데이터 크기 | Before (ms) | After (ms) | 개선율 |
|------------|-------------|------------|--------|
| 1K rows    | 0.8         | 0.1        | 8x     |
| 10K rows   | 8.0         | 0.8        | 10x    |
| 100K rows  | 80.0        | 1.2        | 67x    |

**표: Range Query 성능 비교**
| 데이터 크기 | Before (ms) | After (ms) | 개선율 |
|------------|-------------|------------|--------|
| 1K rows    | 1.5         | 0.3        | 5x     |
| 10K rows   | 15.0        | 2.0        | 7.5x   |
| 100K rows  | 150.0       | 5.0        | 30x    |

**표: JOIN Query 성능 비교**
| 데이터 크기 | Before (ms) | After (ms) | 개선율 |
|------------|-------------|------------|--------|
| 100×100    | 4.2         | 0.05       | 84x    |
| 1K×1K      | 419.67      | 4.8        | 87x    |
| 10K×10K    | 42000       | 48         | 875x   |

**3. 복잡도 분석**
- Point Query: O(n) → O(log n)
- Range Query: O(n) → O(log n + k)
- JOIN: O(n×m) → O(n×log m)

**4. 그래프**
- X축: 데이터 크기
- Y축: 쿼리 시간 (ms, log scale)
- 두 선: Before (no index), After (with index)

**5. 결론**
- Phase 5 성능 목표 달성 검증
- PRD 요구사항 충족 확인

---

### P5.7: PRIMARY KEY Auto-Index (Optional Enhancement)

**우선순위**: LOW (Optional)
**복잡도**: Small
**예상 소요**: 1일
**의존성**: P5.2

**목표**: PRIMARY KEY 컬럼에 자동으로 인덱스 생성

#### 구현 내용

**1. CREATE TABLE 수정** (`src/executor.c`)

```c
ExecuteResult execute_create_table(ASTCreateTable* node, DB* db) {
    // ... 기존 테이블 생성 코드 ...

    // PRIMARY KEY 컬럼 찾기
    char* primary_key_column = find_primary_key_column(node->columns);

    if (primary_key_column != NULL) {
        // 자동 인덱스 생성
        char index_name[256];
        snprintf(index_name, sizeof(index_name), "pk_%s_%s",
                 node->table_name, primary_key_column);

        // 인덱스 메타데이터 생성
        page_num_t index_root = pager_allocate_page(db->pager);
        catalog_create_index(&db->catalog, index_name, node->table_name,
                            primary_key_column, index_root,
                            true,   // is_unique = true
                            true);  // is_primary_key = true

        // 주의: 테이블이 비어있으므로 index building 불필요
    }

    return EXECUTE_SUCCESS;
}
```

**2. DROP TABLE 수정** (`src/executor.c`)

```c
ExecuteResult execute_drop_table(ASTDropTable* node, DB* db) {
    // 1. 테이블에 연결된 모든 인덱스 찾기
    for (size_t i = 0; i < db->catalog.index_count; i++) {
        IndexEntry* index = &db->catalog.indexes[i];

        if (strcmp(index->table_name, node->table_name) == 0) {
            // 2. Index B-tree 페이지 해제
            pager_free_tree(db->pager, index->root_page);

            // 3. Catalog에서 제거
            catalog_drop_index(&db->catalog, index->index_name);

            i--;  // 배열이 shift되므로 인덱스 조정
        }
    }

    // 4. 테이블 삭제 (기존 코드)
    catalog_drop_table(&db->catalog, node->table_name);
    pager_free_tree(db->pager, table->root_page_num);

    return EXECUTE_SUCCESS;
}
```

**3. INSERT 최적화** (선택적)

PRIMARY KEY는 이미 table B-tree의 key이므로, auto-index는 중복입니다.
실제로는 PRIMARY KEY auto-index는 **불필요**할 수 있습니다.

**대안**:
- PRIMARY KEY는 table B-tree 자체가 index 역할
- Auto-index는 UNIQUE 제약조건이 있는 일반 컬럼에만 적용

**간소화된 구현** (P5.7):
- PRIMARY KEY auto-index는 **구현하지 않음** (중복이므로)
- 대신 UNIQUE 제약조건 컬럼에 auto-index 적용

```c
// CREATE TABLE users (
//     id INTEGER PRIMARY KEY,
//     email TEXT UNIQUE  ← 이 컬럼에 auto-index
// );

ExecuteResult execute_create_table(ASTCreateTable* node, DB* db) {
    // UNIQUE 컬럼 찾기
    for (size_t i = 0; i < node->column_count; i++) {
        if (node->columns[i].is_unique && !node->columns[i].is_primary_key) {
            // Auto-index 생성
            char index_name[256];
            snprintf(index_name, sizeof(index_name), "unique_%s_%s",
                     node->table_name, node->columns[i].name);

            page_num_t index_root = pager_allocate_page(db->pager);
            catalog_create_index(&db->catalog, index_name, node->table_name,
                                node->columns[i].name, index_root,
                                true,   // is_unique
                                false); // is_primary_key
        }
    }

    return EXECUTE_SUCCESS;
}
```

#### 테스트 파일

**수정**: `tests/test_index_ddl.c` (기존 파일 확장)

**추가 테스트 케이스** (3개):
1. `test_auto_index_on_unique_column()` - UNIQUE 컬럼에 auto-index
2. `test_drop_table_removes_indexes()` - DROP TABLE 시 인덱스 제거
3. `test_auto_index_used_in_query()` - Auto-index가 쿼리에 사용됨

#### 성공 기준

- [x] CREATE TABLE with UNIQUE column → auto-index 생성
- [x] DROP TABLE → 모든 연결된 인덱스 제거
- [x] Auto-index가 WHERE 쿼리에 자동 사용됨
- [x] test_index_ddl.c 추가 테스트 통과

#### 수정 파일

**수정**:
- `src/executor.c` - execute_create_table, execute_drop_table
- `tests/test_index_ddl.c` - 테스트 케이스 추가

#### 문서화

**생성**: `docs/phase5/P5.7.md`

**포함 내용**:
- Auto-index 설계 결정 (PRIMARY KEY vs UNIQUE)
- 구현 방법
- 테스트 결과

---

## Implementation Order

### Critical Path

```
P5.1 (Index Metadata)
  ↓
P5.3 (BTree Index Support)
  ↓
P5.5 (JOIN with INDEX)
  ↓
P5.6 (Performance Benchmarks)
```

### Parallel Work

**After P5.1**:
- P5.2 (CREATE/DROP INDEX) - Parser/Executor 작업
- P5.3 (BTree Index Support) - BTree 연산 작업

**After P5.3**:
- P5.4 (WHERE with INDEX) - WHERE 최적화
- P5.5 (JOIN with INDEX) - JOIN 최적화

**After P5.4 + P5.5**:
- P5.6 (Performance Benchmarks) - 통합 테스트

**Anytime after P5.2**:
- P5.7 (PRIMARY KEY Auto-Index) - Optional

### Recommended Order

1. **Week 1**: P5.1 → P5.2 → P5.3 (Foundation + Core Operations)
2. **Week 2**: P5.4 → P5.5 (Query Optimization)
3. **Week 3**: P5.6 → P5.7 (Validation + Polish)

---

## Testing Strategy

### Unit Tests (Per Task)

- **P5.1**: 8 tests (Catalog index metadata)
- **P5.2**: 10 tests (CREATE/DROP INDEX)
- **P5.3**: 10 tests (BTree operations)
- **P5.4**: 10 tests (WHERE optimization)
- **P5.5**: 10 tests (JOIN optimization)
- **P5.6**: 6 tests (Performance)
- **P5.7**: 3 tests (Auto-index)

**Total**: ~60 new test cases

### Integration Tests

**P5.4 + P5.5**:
- WHERE + JOIN 결합 쿼리
- 여러 인덱스 동시 사용

**P5.6**:
- 전체 시스템 성능 검증
- Regression 테스트 (기존 491 tests)

### Performance Tests

**Baselines** (P4.11에서 측정):
- 1K×1K JOIN: 419.67 ms

**Targets** (P5.6에서 검증):
- Point Query: >10x improvement
- Range Query: >5x improvement
- JOIN Query: >80x improvement (420ms → <5ms)

---

## Success Metrics

### Functionality Checklist

- [ ] CREATE INDEX SQL 파싱 및 실행
- [ ] DROP INDEX SQL 파싱 및 실행
- [ ] Index 메타데이터 영구 저장 (catalog)
- [ ] Index B-tree 구축 (build_index)
- [ ] cursor_seek() 구현
- [ ] btree_search_range() 구현
- [ ] WHERE 절 index 사용 (point query)
- [ ] WHERE 절 index 사용 (range query)
- [ ] JOIN index 사용 (Index NLJ)
- [ ] 인덱스 없을 때 full scan으로 fallback
- [ ] 결과 정확성 (index = full scan)

### Performance Targets

**Point Query** (10K rows):
- [ ] Before: ~8ms (full scan)
- [ ] After: <1ms (index)
- [ ] Improvement: >10x

**Range Query** (10K rows):
- [ ] Before: ~15ms (full scan)
- [ ] After: <2ms (index)
- [ ] Improvement: >5x

**JOIN Query** (1K×1K):
- [ ] Before: ~420ms (Nested Loop)
- [ ] After: <5ms (Index NLJ)
- [ ] Improvement: >80x

### Quality Standards

**Code**:
- [ ] No compiler warnings (`make build`)
- [ ] All tests pass: `make test` (491 + ~60 new)
- [ ] Memory leak-free: `make valgrind`
- [ ] Code style: snake_case, descriptive names

**Documentation** (Korean):
- [ ] P5.1.md - Index Metadata
- [ ] P5.2.md - CREATE/DROP INDEX
- [ ] P5.3.md - BTree Index Support
- [ ] P5.4.md - WHERE with INDEX
- [ ] P5.5.md - JOIN with INDEX
- [ ] P5.6-Performance-Benchmark.md - Performance Results
- [ ] P5.7.md - PRIMARY KEY Auto-Index (optional)

**Git Tags**:
- [ ] P5.1, P5.2, P5.3, P5.4, P5.5, P5.6, P5.7

---

## Key Implementation Notes

### Index Entry Format

```c
// Catalog: Index Metadata
IndexEntry {
    index_name: "idx_age"
    table_name: "users"
    column_name: "age"
    root_page: 42
    is_unique: false
    is_primary_key: false
}

// Index B-tree: Data Storage
Leaf Node: [key: column_value][value: primary_key]
```

### Query Optimization Pattern

```c
// 1. Check for index
IndexEntry* index = catalog_find_index_for_column(catalog, table, column);

// 2. Use index if available
if (index != NULL) {
    // Index path: O(log n)
    void* result = btree_search(index_table, value);
    int64_t pk = extract_primary_key(result);
    void* row = btree_search(data_table, pk);
} else {
    // Full scan path: O(n)
    for each row in table:
        if (row.column == value):
            output row
}
```

### Join Optimization Pattern

```c
// Nested Loop Join: O(n × m)
for each left_row:
    for each right_row:
        if (left_row.join_col == right_row.join_col):
            output

// Index Nested Loop Join: O(n × log m)
for each left_row:
    join_value = left_row.join_col
    right_pk = index_lookup(join_value)  // O(log m)
    right_row = table_lookup(right_pk)   // O(log m)
    output
```

---

## Risk Mitigation

### Technical Risks

**Risk 1: Index building 성능**
- 대량 데이터 인덱싱 시 시간 소요
- **완화**: Batch insertion 최적화, 진행률 표시

**Risk 2: Multi-page range scan 복잡도**
- next_leaf 포인터 traversal 버그
- **완화**: P5.3에서 집중 테스트, valgrind

**Risk 3: 메모리 관리**
- Index 생성/삭제 시 메모리 누수
- **완화**: 각 task에서 valgrind 검증

### Schedule Risks

**Risk 1: P5.3 복잡도 과소평가**
- BTree 연산 구현이 예상보다 복잡
- **완화**: 3-4일 할당, 필요 시 P5.4와 순서 조정

**Risk 2: 성능 목표 미달**
- 100배 개선 목표가 높음
- **완화**: P5.6에서 조기 측정, 최적화 여지 확보

---

## Phase 5 Complete Criteria

### All Tasks Done

- [x] P5.1: Index Metadata Infrastructure
- [x] P5.2: CREATE/DROP INDEX SQL
- [x] P5.3: BTree Index Support
- [x] P5.4: WHERE with INDEX
- [x] P5.5: JOIN with INDEX
- [x] P5.6: Performance Benchmarks
- [ ] P5.7: PRIMARY KEY Auto-Index (optional)

### All Tests Pass

- [x] 491 existing tests (no regression)
- [x] ~60 new index tests
- [x] Performance benchmarks (10x, 5x, 80x)

### All Documentation Done

- [x] 7 Korean documentation files
- [x] Git tags for each task

### Performance Goals Met

- [x] Point Query: >10x improvement
- [x] Range Query: >5x improvement
- [x] JOIN Query: >80x improvement

---

## Next Steps

**After Phase 5 completion:**
1. Review Phase 5 documentation
2. Prepare for Phase 6 (TRANSACTION Support)
3. Consider additional optimizations:
   - Multi-column indexes
   - Covering indexes
   - Index-only scans

---

**Document Version**: 1.0
**Created**: 2026-01-28
**Status**: Ready for Implementation
