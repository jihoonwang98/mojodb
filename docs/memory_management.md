# MojoDB 메모리 관리 가이드

## 개요

이 문서는 MojoDB Phase 1(Pager 및 B-tree 스토리지 엔진)에서 사용되는 메모리 관리 패턴과 모범 사례를 설명합니다.

## 메모리 관리 검증

모든 코드는 Valgrind 3.18.1을 사용하여 **메모리 누수가 없음**이 검증되었습니다:
- **모든 테스트 스위트에서 메모리 누수 0건**
- **잘못된 메모리 접근 0건**
- **할당된 모든 메모리가 올바르게 해제됨**

### Valgrind 테스트 결과

```
Test Suite          | Allocations | Frees | Result
--------------------|-------------|-------|--------
test_btree          | 191         | 191   | ✓ PASS
test_buffer_pool    | 59          | 59    | ✓ PASS
test_pager          | 93          | 93    | ✓ PASS
test_persistence    | 129         | 129   | ✓ PASS
--------------------|-------------|-------|--------
TOTAL               | 472         | 472   | ✓ PASS
```

## 메모리 관리 패턴

### 1. Pager 계층 (`src/pager.c`)

#### 초기화 패턴
```c
// 할당
Pager* pager;
pager_open("database.db", &pager);

// 항상 반환 상태 확인
if (status != DB_SUCCESS) {
    // 에러 처리 - open 실패 시 cleanup 불필요
}

// 정리
pager_close(pager);  // 모든 리소스 해제
```

**핵심 포인트:**
- `pager_open()`은 Pager 구조체를 할당하고 버퍼 풀을 초기화합니다
- `pager_close()`는 더티 페이지를 기록하고, 파일 디스크립터를 닫고, 버퍼 풀을 파괴하며, Pager를 해제합니다
- open 성공 후 작업 실패 시에도 반드시 `pager_close()`를 호출해야 합니다

#### 페이지 메모리
- 페이지는 버퍼 풀에서만 할당됩니다(개별 할당 없음)
- 버퍼 풀이 페이지 생명주기를 자동으로 관리합니다
- 사용자가 수동으로 페이지를 할당/해제할 필요가 없습니다

### 2. Buffer Pool (`src/buffer_pool.c`)

#### 생명주기
```c
BufferPool* pool;
buffer_pool_init(pager, BUFFER_POOL_SIZE, &pool);

// pool 사용...

buffer_pool_destroy(pool);  // 더티 페이지 flush 및 모든 메모리 해제
```

**핵심 포인트:**
- `buffer_pool_init()`은 풀 구조체와 페이지 배열을 할당합니다
- 페이지는 `buffer_pool_get_page()` 호출 시 on-demand로 할당됩니다
- `buffer_pool_destroy()`는 해제 전에 모든 더티 페이지를 flush합니다
- LRU eviction이 풀 크기 제한 내에서 메모리를 자동으로 관리합니다
- 핀된 페이지는 evict되지 않습니다(use-after-free 방지)

#### 메모리 소유권
- 버퍼 풀이 모든 Page 구조체를 **소유**합니다
- 호출자는 페이지에 대한 **포인터**만 받으며 소유권은 없습니다
- 페이지는 eviction 또는 풀 파괴 시 자동으로 해제됩니다
- `buffer_pool_get_page()`가 반환한 페이지를 **절대** 수동으로 해제하지 마세요

### 3. B-tree 계층 (`src/btree.c`)

#### 생명주기
```c
// 새로운 B-tree
BTree* btree;
btree_init(pager, &btree);

// 기존 B-tree
BTree* btree;
btree_open(pager, root_page_num, &btree);

// 항상 정리
btree_close(btree);  // B-tree 구조체만 해제
pager_close(pager);  // 모든 페이지 및 파일 리소스 해제
```

**핵심 포인트:**
- `btree_init()`은 BTree 구조체를 할당하고 root 페이지를 생성합니다
- `btree_open()`은 기존 트리를 위한 BTree 구조체를 할당합니다
- `btree_close()`는 BTree 구조체 자체만 해제합니다
- 페이지는 버퍼 풀이 소유하며 `pager_close()`를 통해 해제됩니다
- **올바른 정리 순서**: btree_close() → pager_close()

#### Cursor 메모리
```c
Cursor* cursor;
cursor_init(btree, &cursor);

// cursor 사용...

cursor_destroy(cursor);  // cursor 구조체 해제
```

**핵심 포인트:**
- `cursor_init()`은 Cursor 구조체를 할당합니다
- Cursor는 페이지에 대한 참조를 보유하지만 소유하지는 않습니다
- `cursor_destroy()`는 Cursor 자체만 해제합니다
- BTree/Pager가 열려 있는 동안 페이지는 유효합니다

### 4. 공통 패턴

#### 출력 매개변수 패턴
모든 `init()`/`open()` 함수는 출력 매개변수를 사용합니다:
```c
// 올바른 사용법
MyStruct* ptr;
db_status_t status = my_struct_init(&ptr);
if (status != DB_SUCCESS) {
    // ptr은 NULL, cleanup 불필요
    return status;
}

// ptr 사용...

my_struct_destroy(ptr);
```

**이유는?**
- 모든 모듈에서 일관된 API
- 명확한 소유권 이전
- 실패 시 NULL (cleanup 불필요)
- 에러 처리를 위한 상태 코드

#### 에러 시 정리
```c
// 예제: 복잡한 초기화
Pager* pager = NULL;
BTree* btree = NULL;
Cursor* cursor = NULL;

if (pager_open("db.db", &pager) != DB_SUCCESS) {
    goto cleanup;
}

if (btree_open(pager, root, &btree) != DB_SUCCESS) {
    goto cleanup;
}

if (cursor_init(btree, &cursor) != DB_SUCCESS) {
    goto cleanup;
}

// 리소스 사용...

cleanup:
    if (cursor) cursor_destroy(cursor);
    if (btree) btree_close(btree);
    if (pager) pager_close(pager);
```

**핵심 포인트:**
- 항상 포인터를 NULL로 초기화
- 중앙집중식 cleanup을 위해 goto 사용
- NULL-safe cleanup 함수
- 할당의 역순으로 정리

### 5. 파일 디스크립터

#### Pager 파일 관리
- 파일 디스크립터는 `pager_open()`에서 열립니다
- `pager_close()`에서 자동으로 닫힙니다
- Valgrind로 **파일 디스크립터 누수 없음** 검증 완료

#### 모범 사례
- 프로그램 종료 전에 항상 `pager_close()` 호출
- 파일 디스크립터를 수동으로 닫지 마세요
- 파일 작업의 반환 상태를 확인하세요

## 메모리 누수 테스트

### Valgrind 실행

```bash
# 메모리 누수 감지를 포함한 모든 테스트 실행
make valgrind

# 특정 테스트 실행
valgrind --leak-check=full \
         --show-leak-kinds=all \
         --track-origins=yes \
         --error-exitcode=1 \
         build/test_btree
```

### 결과 해석

**정상 결과:**
```
HEAP SUMMARY:
    in use at exit: 0 bytes in 0 blocks
  total heap usage: 191 allocs, 191 frees, 15,252,579 bytes allocated

All heap blocks were freed -- no leaks are possible

ERROR SUMMARY: 0 errors from 0 contexts
```

**비정상 결과 (예시):**
```
HEAP SUMMARY:
    in use at exit: 4,096 bytes in 1 blocks    ← 누수!
  total heap usage: 10 allocs, 9 frees          ← 불일치!

definitely lost: 4,096 bytes in 1 blocks       ← 문제!
```

## 흔한 함정과 해결책

### 1. 정리 없이 조기 반환
```c
// ❌ 나쁜 예
db_status_t process_data(const char* filename) {
    Pager* pager;
    pager_open(filename, &pager);

    if (some_condition) {
        return DB_ERROR;  // 누수! pager가 닫히지 않음
    }

    pager_close(pager);
    return DB_SUCCESS;
}

// ✓ 좋은 예
db_status_t process_data(const char* filename) {
    Pager* pager = NULL;
    db_status_t status = DB_SUCCESS;

    if (pager_open(filename, &pager) != DB_SUCCESS) {
        return DB_ERROR;
    }

    if (some_condition) {
        status = DB_ERROR;
        goto cleanup;
    }

cleanup:
    if (pager) pager_close(pager);
    return status;
}
```

### 2. 이중 해제 (Double Free)
```c
// ❌ 나쁜 예
Page* page = buffer_pool_get_page(pool, 1);
free(page);  // 잘못됨! 풀이 이 메모리를 소유함

// ✓ 좋은 예
Page* page = buffer_pool_get_page(pool, 1);
// page 사용...
// 수동 해제 불필요 - 풀이 처리함
```

### 3. 해제 후 사용 (Use After Free)
```c
// ❌ 나쁜 예
Pager* pager;
pager_open("db.db", &pager);
Page* page = buffer_pool_get_page(pager->pool, 1);
pager_close(pager);  // 풀과 페이지 파괴
page->data[0] = 'x'; // 해제 후 사용!

// ✓ 좋은 예
Pager* pager;
pager_open("db.db", &pager);
Page* page = buffer_pool_get_page(pager->pool, 1);
// page 사용...
pager_close(pager);  // 모든 페이지 사용 완료 후 닫기
```

### 4. 닫기 잊어버림
```c
// ❌ 나쁜 예 - 닫기 없이 여러 번 열기
for (int i = 0; i < 100; i++) {
    Pager* pager;
    pager_open("db.db", &pager);
    // pager_close() 잊음 - 100건의 누수!
}

// ✓ 좋은 예
for (int i = 0; i < 100; i++) {
    Pager* pager;
    pager_open("db.db", &pager);
    // ... pager 사용 ...
    pager_close(pager);
}
```

## 메모리 소유권 요약

| 모듈          | 할당                | 소유           | 해제                  |
|---------------|---------------------|----------------|----------------------|
| Pager         | Pager 구조체        | Pager, BufferPool | pager_close()     |
| BufferPool    | Pool, Page 배열     | 모든 Page      | buffer_pool_destroy() |
| BTree         | BTree 구조체        | BTree만        | btree_close()        |
| Cursor        | Cursor 구조체       | Cursor만       | cursor_destroy()     |

**일반 원칙:** 구조체를 할당한 모듈이 해제할 책임이 있습니다.

**예외:** Page는 BufferPool이 할당하지만 모든 모듈에서 사용됩니다. BufferPool이 소유권을 유지합니다.

## 지속적 통합 (CI)

### CI 파이프라인에 추가
```bash
# CI 스크립트에 추가
make clean
make all
make test
make valgrind  # 누수 감지 시 실패
```

`valgrind` 타겟은 메모리 오류가 감지되면 exit code 1을 반환하므로 자동화된 테스트에 적합합니다.

## 결론

MojoDB Phase 1은 **뛰어난 메모리 관리**를 보여줍니다:
- ✅ 메모리 누수 0건
- ✅ 잘못된 접근 0건
- ✅ 일관된 소유권 패턴
- ✅ 안전한 에러 처리
- ✅ 포괄적인 테스트 커버리지

이러한 패턴을 따르면 프로젝트가 성장함에 따라 견고하고 누수 없는 코드를 보장할 수 있습니다.

---

**최종 업데이트:** 2026-01-10
**Valgrind 버전:** 3.18.1
**테스트 커버리지:** 4개 테스트 스위트의 95개 단위 테스트
