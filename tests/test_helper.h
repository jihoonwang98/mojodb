#ifndef MOJODB_TEST_HELPER_H
#define MOJODB_TEST_HELPER_H

#include "unity/unity.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* 테스트 데이터베이스 파일 경로 */
#define TEST_DB_FILE "test_mojodb.db"

/* 테스트 전후 데이터베이스 파일 정리 */
static inline void cleanup_test_db(void) {
    unlink(TEST_DB_FILE);
}

/* 공통 setUp 함수 */
void setUp(void) {
    cleanup_test_db();
}

/* 공통 tearDown 함수 */
void tearDown(void) {
    cleanup_test_db();
}

#endif /* MOJODB_TEST_HELPER_H */
