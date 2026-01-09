# MojoDB Testing Guide

## 개요
MojoDB는 Unity 테스트 프레임워크를 사용하여 단위 테스트를 작성합니다.

## Unity 프레임워크

### 선택 이유
- **경량**: 단일 C 파일 + 헤더 2개
- **순수 C**: C++ 의존성 없음 (MojoDB는 C11 프로젝트)
- **교육적**: 임베디드 시스템용으로 설계되어 코드가 간결하고 명확
- **충분한 기능**: assertion, test fixture, 리포팅 등 필요한 기능 제공

### 버전
Unity 2.6.1

---

## 테스트 작성 방법

### 기본 구조

```c
#include "test_helper.h"
#include "module_to_test.h"

/* 테스트 함수 */
void test_example_function(void) {
    /* 테스트 코드 */
    TEST_ASSERT_TRUE(1 + 1 == 2);
}

/* main 함수 */
int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_example_function);
    return UNITY_END();
}
```

### 테스트 함수 규칙
1. 함수명은 `test_`로 시작
2. 매개변수 없음: `void test_name(void)`
3. 반환값 없음 (void)
4. `RUN_TEST()` 매크로로 실행

---

## Unity Assertion 매크로

### 기본 검증

```c
/* Boolean 검증 */
TEST_ASSERT_TRUE(condition);     /* condition이 참이어야 함 */
TEST_ASSERT_FALSE(condition);    /* condition이 거짓이어야 함 */
TEST_ASSERT(condition);          /* TEST_ASSERT_TRUE와 동일 */
```

### 정수 비교 (권장)

```c
/* 부호 있는 정수 */
TEST_ASSERT_EQUAL_INT(expected, actual);      /* int 비교 */
TEST_ASSERT_EQUAL_INT8(expected, actual);     /* int8_t 비교 */
TEST_ASSERT_EQUAL_INT16(expected, actual);    /* int16_t 비교 */
TEST_ASSERT_EQUAL_INT32(expected, actual);    /* int32_t 비교 */
TEST_ASSERT_EQUAL_INT64(expected, actual);    /* int64_t 비교 */

/* 부호 없는 정수 */
TEST_ASSERT_EQUAL_UINT(expected, actual);     /* unsigned int 비교 */
TEST_ASSERT_EQUAL_UINT8(expected, actual);    /* uint8_t 비교 */
TEST_ASSERT_EQUAL_UINT16(expected, actual);   /* uint16_t 비교 */
TEST_ASSERT_EQUAL_UINT32(expected, actual);   /* uint32_t 비교 */
TEST_ASSERT_EQUAL_UINT64(expected, actual);   /* uint64_t 비교 */

/* HEX 형식 */
TEST_ASSERT_EQUAL_HEX8(expected, actual);     /* uint8_t hex 비교 */
TEST_ASSERT_EQUAL_HEX16(expected, actual);    /* uint16_t hex 비교 */
TEST_ASSERT_EQUAL_HEX32(expected, actual);    /* uint32_t hex 비교 */
TEST_ASSERT_EQUAL_HEX64(expected, actual);    /* uint64_t hex 비교 */
```

### 포인터 검증

```c
TEST_ASSERT_NULL(pointer);       /* pointer가 NULL이어야 함 */
TEST_ASSERT_NOT_NULL(pointer);   /* pointer가 NULL이 아니어야 함 */
```

### 메모리 비교

```c
TEST_ASSERT_EQUAL_MEMORY(expected, actual, len);  /* len 바이트 비교 */
```

### 문자열 비교

```c
TEST_ASSERT_EQUAL_STRING(expected, actual);          /* 문자열 동등성 */
TEST_ASSERT_EQUAL_STRING_LEN(expected, actual, len); /* len 글자만 비교 */
```

---

## test_helper.h 사용

### setUp / tearDown

MojoDB의 모든 테스트는 자동으로 setUp/tearDown을 호출합니다:

```c
/* test_helper.h에 정의됨 */
void setUp(void) {
    cleanup_test_db();  /* 테스트 DB 파일 삭제 */
}

void tearDown(void) {
    cleanup_test_db();  /* 테스트 DB 파일 삭제 */
}
```

- **setUp**: 각 테스트 **전**에 자동 호출
- **tearDown**: 각 테스트 **후**에 자동 호출

### 테스트 DB 파일

```c
#define TEST_DB_FILE "test_mojodb.db"
```

모든 테스트는 `test_mojodb.db` 파일을 사용합니다. setUp/tearDown이 자동으로 정리합니다.

---

## 테스트 작성 예시

### 구조체 크기 검증

```c
void test_page_header_size(void) {
    /* TEST_ASSERT_TRUE 사용 */
    TEST_ASSERT_TRUE(sizeof(PageHeader) == 8);

    /* 또는 TEST_ASSERT_EQUAL_UINT 사용 (권장) */
    TEST_ASSERT_EQUAL_UINT(8, sizeof(PageHeader));
}
```

### 상수 검증

```c
void test_page_constants(void) {
    /* 정수 비교는 TEST_ASSERT_EQUAL_INT 권장 */
    TEST_ASSERT_EQUAL_INT(4096, PAGE_SIZE);
    TEST_ASSERT_EQUAL_INT(14, LEAF_NODE_HEADER_SIZE);
}
```

### 함수 반환값 검증

```c
void test_pager_open_new_file(void) {
    Pager* pager = NULL;
    Status s = pager_open(TEST_DB_FILE, &pager);

    /* enum 비교는 EQUAL_INT 사용 */
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_NOT_NULL(pager);

    pager_close(pager);
}
```

### 메모리 내용 검증

```c
void test_metadata_page_magic(void) {
    MetadataPage meta;
    metadata_page_init(&meta);

    u32 expected_magic = MOJODB_MAGIC;
    TEST_ASSERT_EQUAL_MEMORY(&expected_magic, &meta.magic, sizeof(u32));
}
```

---

## 빌드 및 실행

### 모든 테스트 빌드 및 실행

```bash
make test
```

**출력 예시**:
```
gcc -Wall -Wextra -std=c11 -g -Itests/unity -c tests/unity/unity.c -o build/unity.o
gcc -Wall -Wextra -std=c11 -g -Iinclude -Itests/unity tests/test_pager.c  build/unity.o -o build/test_pager
Running build/test_pager...
tests/test_pager.c:53:test_pager_structures_defined:PASS
tests/test_pager.c:54:test_page_constants:PASS

-----------------------
2 Tests 0 Failures 0 Ignored
OK
All tests passed.
```

### 개별 테스트 실행

```bash
./build/test_pager
```

### 빌드 정리

```bash
make clean
```

---

## 테스트 파일 구조

```
tests/
├── unity/              # Unity 프레임워크
│   ├── unity.c
│   ├── unity.h
│   ├── unity_internals.h
│   └── unity_config.h
├── test_helper.h       # 공통 테스트 유틸리티
├── test_pager.c        # Pager 모듈 테스트
└── test_btree.c        # B-tree 모듈 테스트 (나중에)
```

---

## 새 테스트 파일 추가 방법

### 1. 테스트 파일 생성

`tests/test_module.c` 파일을 생성:

```c
#include "test_helper.h"
#include "module.h"

void test_module_function(void) {
    /* 테스트 코드 */
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_module_function);
    return UNITY_END();
}
```

### 2. 빌드

Makefile이 자동으로 `tests/test_*.c` 파일을 인식합니다:

```bash
make test
```

---

## 디버깅

### GDB로 테스트 디버깅

```bash
gdb ./build/test_pager
(gdb) break test_pager_open_new_file
(gdb) run
```

### Valgrind로 메모리 누수 검사

```bash
valgrind --leak-check=full ./build/test_pager
```

---

## 모범 사례

### 1. 테스트 함수는 독립적이어야 함
- 각 테스트는 다른 테스트에 의존하지 않아야 함
- setUp/tearDown을 활용하여 초기화/정리

### 2. 테스트 이름은 명확하게
```c
/* Good */
void test_pager_allocate_page_returns_valid_page_number(void)

/* Bad */
void test1(void)
```

### 3. 하나의 테스트에 하나의 검증
- 여러 assertion을 사용할 수 있지만, 논리적으로 하나의 기능만 테스트
- 복잡한 시나리오는 여러 테스트로 분리

### 4. 에러 케이스도 테스트
```c
void test_pager_open_invalid_path(void) {
    Pager* pager = NULL;
    Status s = pager_open("/invalid/path/db.db", &pager);
    TEST_ASSERT_TRUE(s == STATUS_IO_ERROR);
    TEST_ASSERT_NULL(pager);
}
```

---

## 참고 자료

- [Unity GitHub](https://github.com/ThrowTheSwitch/Unity)
- [Unity Documentation](http://www.throwtheswitch.org/unity)
- [Unity Assertions Reference](https://github.com/ThrowTheSwitch/Unity/blob/master/docs/UnityAssertionsReference.md)

---

## 현재 테스트 상태

### P1.4 완료
- ✅ `test_pager_structures_defined`: 페이지 구조체 크기 검증
- ✅ `test_page_constants`: 페이지 상수 검증
- ✅ `test_assert_equal_macros`: TEST_ASSERT_EQUAL 매크로 검증

### P1.5 이후 (예정)
- Pager 초기화 테스트
- Pager 읽기/쓰기 테스트
- 프리 페이지 관리 테스트
- B-tree 노드 테스트

---

## 문제 해결

### Unity 버전 확인

MojoDB는 **최신 Unity (GitHub master)**를 사용합니다.

```bash
# Unity 버전 확인
head -15 tests/unity/unity.h | grep VERSION
```

**중요**: Unity 구버전에는 `UnityAssertEqualIntNumber()`와 `UnityAssertEqualUintNumber()` 함수가 없을 수 있습니다. 이 경우 `TEST_ASSERT_EQUAL_INT/UINT` 매크로가 "undefined reference" 오류를 발생시킵니다.

### 해결 방법

최신 Unity 소스를 다운로드하세요:

```bash
cd tests/unity
curl -sSL https://raw.githubusercontent.com/ThrowTheSwitch/Unity/master/src/unity.c -o unity.c
curl -sSL https://raw.githubusercontent.com/ThrowTheSwitch/Unity/master/src/unity.h -o unity.h
curl -sSL https://raw.githubusercontent.com/ThrowTheSwitch/Unity/master/src/unity_internals.h -o unity_internals.h
```

### 링크 오류 디버깅

만약 assertion 함수에서 "undefined reference" 오류가 발생하면:

1. **Unity 오브젝트 파일 확인**:
```bash
nm build/unity.o | grep UnityAssert
```

2. **함수가 없다면**: Unity 버전이 오래되었거나 불완전함
3. **해결**: 위의 "해결 방법" 참조

### 참고 자료

- [Unity Getting Started Guide](https://github.com/ThrowTheSwitch/Unity/blob/master/docs/UnityGettingStartedGuide.md)
- [Unity Configuration Guide](https://github.com/ThrowTheSwitch/Unity/blob/master/docs/UnityConfigurationGuide.md)
