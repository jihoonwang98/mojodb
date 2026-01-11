#define _POSIX_C_SOURCE 200809L
#include "unity.h"
#include "../include/parser.h"
#include "../include/tokenizer.h"
#include "../include/ast.h"
#include <stdlib.h>
#include <string.h>

/* ============================================================
 * Unity Setup/Teardown
 * ============================================================ */

void setUp(void) {
    /* Called before each test */
}

void tearDown(void) {
    /* Called after each test */
}

/* ============================================================
 * Test Cases: Parser Initialization and Cleanup
 * ============================================================ */

void test_parser_init_simple_input(void) {
    Parser* parser = NULL;
    Status status = parser_init("SELECT * FROM users;", &parser);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_NOT_NULL(parser);
    TEST_ASSERT_NOT_NULL(parser->tokenizer);
    TEST_ASSERT_NOT_NULL(parser->current_token);
    TEST_ASSERT_EQUAL(0, parser->error_count);

    parser_free(parser);
}

void test_parser_init_korean_input(void) {
    Parser* parser = NULL;
    Status status = parser_init("users에서 모든 컬럼 조회", &parser);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_NOT_NULL(parser);
    TEST_ASSERT_NOT_NULL(parser->current_token);

    parser_free(parser);
}

void test_parser_init_null_input(void) {
    Parser* parser = NULL;
    Status status = parser_init(NULL, &parser);

    TEST_ASSERT_EQUAL(STATUS_ERROR, status);
    TEST_ASSERT_NULL(parser);
}

void test_parser_init_empty_input(void) {
    Parser* parser = NULL;
    Status status = parser_init("", &parser);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_NOT_NULL(parser);

    parser_free(parser);
}

void test_parser_free_null(void) {
    // Should not crash
    parser_free(NULL);
}

/* ============================================================
 * Test Cases: Token Management
 * ============================================================ */

void test_parser_current_type(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    TokenType type = parser_current_type(parser);
    TEST_ASSERT_EQUAL(TOKEN_SELECT, type);

    parser_free(parser);
}

void test_parser_current_value(void) {
    Parser* parser = NULL;
    parser_init("users에서 모든 컬럼 조회", &parser);

    // First token should be identifier "users"
    const char* value = parser_current_value(parser);
    TEST_ASSERT_NOT_NULL(value);
    TEST_ASSERT_EQUAL_STRING("users", value);

    parser_free(parser);
}

void test_parser_advance(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    TEST_ASSERT_EQUAL(TOKEN_SELECT, parser_current_type(parser));

    Status status = parser_advance(parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_EQUAL(TOKEN_ASTERISK, parser_current_type(parser));

    status = parser_advance(parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_EQUAL(TOKEN_FROM, parser_current_type(parser));

    parser_free(parser);
}

void test_parser_advance_to_eof(void) {
    Parser* parser = NULL;
    parser_init("SELECT", &parser);

    TEST_ASSERT_EQUAL(TOKEN_SELECT, parser_current_type(parser));

    Status status = parser_advance(parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_EQUAL(TOKEN_EOF, parser_current_type(parser));

    // Advancing past EOF should still work
    status = parser_advance(parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_EQUAL(TOKEN_EOF, parser_current_type(parser));

    parser_free(parser);
}

void test_parser_match_success(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    bool matched = parser_match(parser, TOKEN_SELECT);
    TEST_ASSERT_TRUE(matched);

    parser_free(parser);
}

void test_parser_match_failure(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    bool matched = parser_match(parser, TOKEN_INSERT);
    TEST_ASSERT_FALSE(matched);

    parser_free(parser);
}

void test_parser_expect_success(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    Status status = parser_expect(parser, TOKEN_SELECT);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_FALSE(parser_has_errors(parser));

    // After expect, should advance to next token
    TEST_ASSERT_EQUAL(TOKEN_ASTERISK, parser_current_type(parser));

    parser_free(parser);
}

void test_parser_expect_failure(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    Status status = parser_expect(parser, TOKEN_INSERT);
    TEST_ASSERT_EQUAL(STATUS_ERROR, status);
    TEST_ASSERT_TRUE(parser_has_errors(parser));

    parser_free(parser);
}

void test_parser_expect_sequence(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, parser_expect(parser, TOKEN_SELECT));
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, parser_expect(parser, TOKEN_ASTERISK));
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, parser_expect(parser, TOKEN_FROM));
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, parser_current_type(parser));

    parser_free(parser);
}

/* ============================================================
 * Test Cases: Error Handling
 * ============================================================ */

void test_parser_error_single(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    TEST_ASSERT_FALSE(parser_has_errors(parser));
    TEST_ASSERT_EQUAL(0, parser->error_count);

    parser_error(parser, "Test error message");

    TEST_ASSERT_TRUE(parser_has_errors(parser));
    TEST_ASSERT_EQUAL(1, parser->error_count);

    char* errors = parser_get_errors(parser);
    TEST_ASSERT_NOT_NULL(errors);
    TEST_ASSERT_TRUE(strstr(errors, "Test error message") != NULL);
    free(errors);

    parser_free(parser);
}

void test_parser_error_multiple(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    parser_error(parser, "First error");
    parser_error(parser, "Second error");
    parser_error(parser, "Third error");

    TEST_ASSERT_EQUAL(3, parser->error_count);

    char* errors = parser_get_errors(parser);
    TEST_ASSERT_NOT_NULL(errors);
    TEST_ASSERT_TRUE(strstr(errors, "First error") != NULL);
    TEST_ASSERT_TRUE(strstr(errors, "Second error") != NULL);
    TEST_ASSERT_TRUE(strstr(errors, "Third error") != NULL);
    free(errors);

    parser_free(parser);
}

void test_parser_get_errors_no_errors(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    char* errors = parser_get_errors(parser);
    TEST_ASSERT_NULL(errors);

    parser_free(parser);
}

void test_parser_error_korean_message(void) {
    Parser* parser = NULL;
    parser_init("users에서 조회", &parser);

    parser_error(parser, "한글 에러 메시지 테스트");

    char* errors = parser_get_errors(parser);
    TEST_ASSERT_NOT_NULL(errors);
    TEST_ASSERT_TRUE(strstr(errors, "한글 에러 메시지 테스트") != NULL);
    free(errors);

    parser_free(parser);
}

/* ============================================================
 * Test Cases: Language Detection (Integration)
 * ============================================================ */

void test_parser_detect_english_select(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    // First token should be SELECT (English verb)
    TEST_ASSERT_EQUAL(TOKEN_SELECT, parser_current_type(parser));

    // This indicates English SQL will be detected
    bool is_english_verb = (parser_current_type(parser) == TOKEN_SELECT ||
                            parser_current_type(parser) == TOKEN_INSERT ||
                            parser_current_type(parser) == TOKEN_CREATE ||
                            parser_current_type(parser) == TOKEN_DROP);
    TEST_ASSERT_TRUE(is_english_verb);

    parser_free(parser);
}

void test_parser_detect_korean_select(void) {
    Parser* parser = NULL;
    parser_init("users에서 모든 컬럼 조회", &parser);

    // First token should be IDENTIFIER (Korean starts with table name)
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, parser_current_type(parser));
    TEST_ASSERT_EQUAL_STRING("users", parser_current_value(parser));

    // This indicates Korean SQL will be detected
    parser_free(parser);
}

void test_parser_detect_english_insert(void) {
    Parser* parser = NULL;
    parser_init("INSERT INTO users VALUES (1, 'Alice');", &parser);

    TEST_ASSERT_EQUAL(TOKEN_INSERT, parser_current_type(parser));

    parser_free(parser);
}

void test_parser_detect_korean_insert(void) {
    Parser* parser = NULL;
    parser_init("users에 (1, 'Alice') 삽입", &parser);

    // Korean SQL starts with table name
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, parser_current_type(parser));

    parser_free(parser);
}

void test_parser_detect_english_create(void) {
    Parser* parser = NULL;
    parser_init("CREATE TABLE users (id INTEGER);", &parser);

    TEST_ASSERT_EQUAL(TOKEN_CREATE, parser_current_type(parser));

    parser_free(parser);
}

void test_parser_detect_korean_create(void) {
    Parser* parser = NULL;
    parser_init("users 테이블 생성 (id 정수)", &parser);

    // Korean SQL starts with table name
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, parser_current_type(parser));

    parser_free(parser);
}

/* ============================================================
 * Test Cases: Edge Cases
 * ============================================================ */

void test_parser_whitespace_handling(void) {
    Parser* parser = NULL;
    parser_init("  \n\t  SELECT   *   FROM   users  ;  ", &parser);

    TEST_ASSERT_EQUAL(TOKEN_SELECT, parser_current_type(parser));
    parser_advance(parser);
    TEST_ASSERT_EQUAL(TOKEN_ASTERISK, parser_current_type(parser));
    parser_advance(parser);
    TEST_ASSERT_EQUAL(TOKEN_FROM, parser_current_type(parser));

    parser_free(parser);
}

void test_parser_utf8_identifier(void) {
    Parser* parser = NULL;
    parser_init("사용자 테이블 생성 (아이디 정수)", &parser);

    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, parser_current_type(parser));
    TEST_ASSERT_EQUAL_STRING("사용자", parser_current_value(parser));

    parser_free(parser);
}

void test_parser_mixed_language_tokens(void) {
    Parser* parser = NULL;
    // Even though this is semantically weird, tokenizer should handle it
    parser_init("SELECT users에서 FROM 테이블", &parser);

    TEST_ASSERT_EQUAL(TOKEN_SELECT, parser_current_type(parser));
    parser_advance(parser);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, parser_current_type(parser));
    parser_advance(parser);
    TEST_ASSERT_EQUAL(TOKEN_에서, parser_current_type(parser));

    parser_free(parser);
}

/* ============================================================
 * Main Test Runner
 * ============================================================ */

int main(void) {
    UNITY_BEGIN();

    /* Initialization Tests */
    RUN_TEST(test_parser_init_simple_input);
    RUN_TEST(test_parser_init_korean_input);
    RUN_TEST(test_parser_init_null_input);
    RUN_TEST(test_parser_init_empty_input);
    RUN_TEST(test_parser_free_null);

    /* Token Management Tests */
    RUN_TEST(test_parser_current_type);
    RUN_TEST(test_parser_current_value);
    RUN_TEST(test_parser_advance);
    RUN_TEST(test_parser_advance_to_eof);
    RUN_TEST(test_parser_match_success);
    RUN_TEST(test_parser_match_failure);
    RUN_TEST(test_parser_expect_success);
    RUN_TEST(test_parser_expect_failure);
    RUN_TEST(test_parser_expect_sequence);

    /* Error Handling Tests */
    RUN_TEST(test_parser_error_single);
    RUN_TEST(test_parser_error_multiple);
    RUN_TEST(test_parser_get_errors_no_errors);
    RUN_TEST(test_parser_error_korean_message);

    /* Language Detection Tests */
    RUN_TEST(test_parser_detect_english_select);
    RUN_TEST(test_parser_detect_korean_select);
    RUN_TEST(test_parser_detect_english_insert);
    RUN_TEST(test_parser_detect_korean_insert);
    RUN_TEST(test_parser_detect_english_create);
    RUN_TEST(test_parser_detect_korean_create);

    /* Edge Case Tests */
    RUN_TEST(test_parser_whitespace_handling);
    RUN_TEST(test_parser_utf8_identifier);
    RUN_TEST(test_parser_mixed_language_tokens);

    return UNITY_END();
}
