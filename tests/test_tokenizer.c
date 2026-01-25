#include "unity.h"
#include "../include/tokenizer.h"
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
 * Test Cases: English Keywords
 * ============================================================ */

void test_tokenize_english_select(void) {
    Tokenizer* tokenizer = NULL;
    Status status = tokenizer_init("SELECT", &tokenizer);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_NOT_NULL(tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_NOT_NULL(token);
    TEST_ASSERT_EQUAL(TOKEN_SELECT, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_NOT_NULL(token);
    TEST_ASSERT_EQUAL(TOKEN_EOF, token->type);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_english_keywords(void) {
    const char* input = "SELECT INSERT CREATE DROP TABLE FROM WHERE VALUES";
    Tokenizer* tokenizer = NULL;
    Status status = tokenizer_init(input, &tokenizer);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    TokenType expected[] = {
        TOKEN_SELECT, TOKEN_INSERT, TOKEN_CREATE, TOKEN_DROP,
        TOKEN_TABLE, TOKEN_FROM, TOKEN_WHERE, TOKEN_VALUES, TOKEN_EOF
    };

    for (int i = 0; i < 9; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

void test_tokenize_english_types(void) {
    const char* input = "INTEGER TEXT";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_TYPE_INTEGER, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_TYPE_TEXT, token->type);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_english_constraints(void) {
    const char* input = "PRIMARY KEY";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_PRIMARY, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_KEY, token->type);
    token_free(token);

    tokenizer_free(tokenizer);
}

/* ============================================================
 * Test Cases: Korean Keywords
 * ============================================================ */

void test_tokenize_korean_verbs(void) {
    const char* input = "조회 삽입 생성 삭제 수정";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_조회, TOKEN_삽입, TOKEN_생성, TOKEN_삭제, TOKEN_수정, TOKEN_EOF
    };

    for (int i = 0; i < 6; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

void test_tokenize_korean_particles(void) {
    const char* input = "에서 에 인";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {TOKEN_에서, TOKEN_에, TOKEN_인, TOKEN_EOF};

    for (int i = 0; i < 4; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

void test_tokenize_korean_nouns(void) {
    const char* input = "테이블 컬럼 모든 전체 모두 값 조건";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_테이블, TOKEN_컬럼, TOKEN_모든, TOKEN_전체,
        TOKEN_모두, TOKEN_값, TOKEN_조건, TOKEN_EOF
    };

    for (int i = 0; i < 8; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

void test_tokenize_korean_types(void) {
    const char* input = "정수 문자열";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_정수, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_문자열, token->type);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_korean_constraints(void) {
    const char* input = "기본 키 주요 키";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {TOKEN_기본, TOKEN_키, TOKEN_주요, TOKEN_키, TOKEN_EOF};

    for (int i = 0; i < 5; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* ============================================================
 * Test Cases: Identifiers
 * ============================================================ */

void test_tokenize_ascii_identifier(void) {
    const char* input = "users my_table table123";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("users", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("my_table", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("table123", token->value);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_korean_identifier(void) {
    const char* input = "사용자 회원정보";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("사용자", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("회원정보", token->value);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_mixed_identifier(void) {
    const char* input = "user_사용자 table123_info";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("user_사용자", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("table123_info", token->value);
    token_free(token);

    tokenizer_free(tokenizer);
}

/* ============================================================
 * Test Cases: Literals
 * ============================================================ */

void test_tokenize_integer_literals(void) {
    const char* input = "0 123 999999";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_INTEGER_LITERAL, token->type);
    TEST_ASSERT_EQUAL_STRING("0", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_INTEGER_LITERAL, token->type);
    TEST_ASSERT_EQUAL_STRING("123", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_INTEGER_LITERAL, token->type);
    TEST_ASSERT_EQUAL_STRING("999999", token->value);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_string_literals(void) {
    const char* input = "'Hello' 'World'";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_STRING_LITERAL, token->type);
    TEST_ASSERT_EQUAL_STRING("Hello", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_STRING_LITERAL, token->type);
    TEST_ASSERT_EQUAL_STRING("World", token->value);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_korean_string_literals(void) {
    const char* input = "'안녕하세요' '한글 문자열'";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_STRING_LITERAL, token->type);
    TEST_ASSERT_EQUAL_STRING("안녕하세요", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_STRING_LITERAL, token->type);
    TEST_ASSERT_EQUAL_STRING("한글 문자열", token->value);
    token_free(token);

    tokenizer_free(tokenizer);
}

/* ============================================================
 * Test Cases: Operators and Punctuation
 * ============================================================ */

void test_tokenize_operators(void) {
    const char* input = "* , ; ( ) = > < != >= <=";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_ASTERISK, TOKEN_COMMA, TOKEN_SEMICOLON,
        TOKEN_LPAREN, TOKEN_RPAREN, TOKEN_EQUALS,
        TOKEN_GT, TOKEN_LT, TOKEN_NE, TOKEN_GE, TOKEN_LE, TOKEN_EOF
    };

    for (int i = 0; i < 12; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* ============================================================
 * Test Cases: Complete SQL Statements
 * ============================================================ */

void test_tokenize_english_select_statement(void) {
    const char* input = "SELECT * FROM users;";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_SELECT, TOKEN_ASTERISK, TOKEN_FROM,
        TOKEN_IDENTIFIER, TOKEN_SEMICOLON, TOKEN_EOF
    };

    for (int i = 0; i < 6; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        if (i == 3) {  // users
            TEST_ASSERT_EQUAL_STRING("users", token->value);
        }
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

void test_tokenize_korean_select_statement(void) {
    const char* input = "users에서 모든 컬럼 조회";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_IDENTIFIER, TOKEN_에서, TOKEN_모든,
        TOKEN_컬럼, TOKEN_조회, TOKEN_EOF
    };

    for (int i = 0; i < 6; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        if (i == 0) {  // users
            TEST_ASSERT_EQUAL_STRING("users", token->value);
        }
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

void test_tokenize_english_insert_statement(void) {
    const char* input = "INSERT INTO users VALUES (1, 'Alice');";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token;

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_INSERT, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_INTO, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("users", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_VALUES, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_LPAREN, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_INTEGER_LITERAL, token->type);
    TEST_ASSERT_EQUAL_STRING("1", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_COMMA, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_STRING_LITERAL, token->type);
    TEST_ASSERT_EQUAL_STRING("Alice", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_RPAREN, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_SEMICOLON, token->type);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_korean_insert_statement(void) {
    const char* input = "users에 (1, 'Alice') 삽입";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token;

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("users", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_에, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_LPAREN, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_INTEGER_LITERAL, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_COMMA, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_STRING_LITERAL, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_RPAREN, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_삽입, token->type);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_english_create_table(void) {
    const char* input = "CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token;

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_CREATE, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_TABLE, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_LPAREN, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("id", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_TYPE_INTEGER, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_PRIMARY, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_KEY, token->type);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_korean_create_table(void) {
    const char* input = "users 테이블 생성 (id 정수 기본 키, name 문자열)";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token;

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("users", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_테이블, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_생성, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_LPAREN, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_IDENTIFIER, token->type);
    TEST_ASSERT_EQUAL_STRING("id", token->value);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_정수, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_기본, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_키, token->type);
    token_free(token);

    tokenizer_free(tokenizer);
}

/* ============================================================
 * Test Cases: P3.1 - WHERE Keywords and Korean Logical Operators
 * ============================================================ */

void test_tokenize_korean_logical_operators(void) {
    const char* input = "그리고 또는";
    Tokenizer* tokenizer = NULL;
    Status status = tokenizer_init(input, &tokenizer);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_NOT_NULL(token);
    TEST_ASSERT_EQUAL(TOKEN_그리고, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_NOT_NULL(token);
    TEST_ASSERT_EQUAL(TOKEN_또는, token->type);
    token_free(token);

    token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_EOF, token->type);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_where_with_korean_logical_ops(void) {
    // Test pattern: "age > 20인 그리고 name = 'Alice'인"
    const char* input = "age > 20 인 그리고 name = 'Alice' 인";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_IDENTIFIER,        // age
        TOKEN_GT,                // >
        TOKEN_INTEGER_LITERAL,   // 20
        TOKEN_인,                // 인 (WHERE marker)
        TOKEN_그리고,            // 그리고 (AND)
        TOKEN_IDENTIFIER,        // name
        TOKEN_EQUALS,            // =
        TOKEN_STRING_LITERAL,    // 'Alice'
        TOKEN_인,                // 인
        TOKEN_EOF
    };

    for (int i = 0; i < 10; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* ============================================================
 * Test Cases: P4.1 - JOIN Keywords
 * ============================================================ */

/* Test basic English JOIN keywords */
void test_tokenize_english_join_keywords(void) {
    const char* input = "JOIN INNER ON";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_JOIN,
        TOKEN_INNER,
        TOKEN_ON,
        TOKEN_EOF
    };

    for (int i = 0; i < 4; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* Test case-insensitive JOIN keywords */
void test_tokenize_join_case_insensitive(void) {
    const char* input = "join JOIN Join inner INNER Inner on ON On";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_JOIN, TOKEN_JOIN, TOKEN_JOIN,
        TOKEN_INNER, TOKEN_INNER, TOKEN_INNER,
        TOKEN_ON, TOKEN_ON, TOKEN_ON,
        TOKEN_EOF
    };

    for (int i = 0; i < 10; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* Test Korean JOIN keywords */
void test_tokenize_korean_join_keywords(void) {
    const char* input = "결합 내부결합 하여 와 과";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_결합,
        TOKEN_내부결합,
        TOKEN_하여,
        TOKEN_와,
        TOKEN_과,
        TOKEN_EOF
    };

    for (int i = 0; i < 6; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* Test Korean JOIN Variant 1: 로 결합하여 */
void test_tokenize_korean_join_variant1(void) {
    const char* input = "users.id = orders.user_id 로 결합하여";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_IDENTIFIER,    // users
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // id
        TOKEN_EQUALS,        // =
        TOKEN_IDENTIFIER,    // orders
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // user_id
        TOKEN_로,            // 로
        TOKEN_결합,          // 결합
        TOKEN_하여,          // 하여
        TOKEN_EOF
    };

    for (int i = 0; i < 11; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* Test Korean JOIN Variant 2: 로 내부결합하여 */
void test_tokenize_korean_join_variant2(void) {
    const char* input = "users.id = orders.user_id 로 내부결합하여";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_IDENTIFIER,    // users
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // id
        TOKEN_EQUALS,        // =
        TOKEN_IDENTIFIER,    // orders
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // user_id
        TOKEN_로,            // 로
        TOKEN_내부결합,      // 내부결합
        TOKEN_하여,          // 하여
        TOKEN_EOF
    };

    for (int i = 0; i < 11; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* Test Korean JOIN Variant 3: 로 INNER JOIN하여 */
void test_tokenize_korean_join_variant3(void) {
    const char* input = "users.id = orders.user_id 로 INNER JOIN하여";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_IDENTIFIER,    // users
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // id
        TOKEN_EQUALS,        // =
        TOKEN_IDENTIFIER,    // orders
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // user_id
        TOKEN_로,            // 로
        TOKEN_INNER,         // INNER
        TOKEN_JOIN,          // JOIN
        TOKEN_하여,          // 하여
        TOKEN_EOF
    };

    for (int i = 0; i < 12; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* Test Korean JOIN Variant 4: 로 JOIN하여 */
void test_tokenize_korean_join_variant4(void) {
    const char* input = "users.id = orders.user_id 로 JOIN하여";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_IDENTIFIER,    // users
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // id
        TOKEN_EQUALS,        // =
        TOKEN_IDENTIFIER,    // orders
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // user_id
        TOKEN_로,            // 로
        TOKEN_JOIN,          // JOIN
        TOKEN_하여,          // 하여
        TOKEN_EOF
    };

    for (int i = 0; i < 11; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* Test complete English JOIN statement */
void test_tokenize_english_join_statement(void) {
    const char* input = "SELECT users.name, orders.total FROM users INNER JOIN orders ON users.id = orders.user_id";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_SELECT,        // SELECT
        TOKEN_IDENTIFIER,    // users
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // name
        TOKEN_COMMA,         // ,
        TOKEN_IDENTIFIER,    // orders
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // total
        TOKEN_FROM,          // FROM
        TOKEN_IDENTIFIER,    // users
        TOKEN_INNER,         // INNER
        TOKEN_JOIN,          // JOIN
        TOKEN_IDENTIFIER,    // orders
        TOKEN_ON,            // ON
        TOKEN_IDENTIFIER,    // users
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // id
        TOKEN_EQUALS,        // =
        TOKEN_IDENTIFIER,    // orders
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // user_id
        TOKEN_EOF
    };

    for (int i = 0; i < 22; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* Test complete Korean JOIN statement (Variant 1) */
void test_tokenize_korean_join_statement_variant1(void) {
    const char* input = "users 와 orders 를 users.id = orders.user_id 로 결합하여 users.name, orders.total 조회";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_IDENTIFIER,    // users
        TOKEN_와,            // 와
        TOKEN_IDENTIFIER,    // orders
        TOKEN_를,            // 를
        TOKEN_IDENTIFIER,    // users
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // id
        TOKEN_EQUALS,        // =
        TOKEN_IDENTIFIER,    // orders
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // user_id
        TOKEN_로,            // 로
        TOKEN_결합,          // 결합
        TOKEN_하여,          // 하여
        TOKEN_IDENTIFIER,    // users
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // name
        TOKEN_COMMA,         // ,
        TOKEN_IDENTIFIER,    // orders
        TOKEN_DOT,           // .
        TOKEN_IDENTIFIER,    // total
        TOKEN_조회,          // 조회
        TOKEN_EOF
    };

    for (int i = 0; i < 23; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* Test mixed Korean JOIN variants in one query */
void test_tokenize_join_mixed_variants(void) {
    const char* input = "로 결합하여 로 내부결합하여 로 INNER JOIN하여 로 JOIN하여";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    TokenType expected[] = {
        TOKEN_로, TOKEN_결합, TOKEN_하여,                      // Variant 1
        TOKEN_로, TOKEN_내부결합, TOKEN_하여,                  // Variant 2
        TOKEN_로, TOKEN_INNER, TOKEN_JOIN, TOKEN_하여,         // Variant 3
        TOKEN_로, TOKEN_JOIN, TOKEN_하여,                      // Variant 4
        TOKEN_EOF
    };

    for (int i = 0; i < 14; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_NOT_NULL(token);
        TEST_ASSERT_EQUAL(expected[i], token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

/* ============================================================
 * Test Cases: Edge Cases
 * ============================================================ */

void test_tokenize_empty_input(void) {
    const char* input = "";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_EOF, token->type);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_whitespace_only(void) {
    const char* input = "   \t\n  ";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_EOF, token->type);
    token_free(token);

    tokenizer_free(tokenizer);
}

void test_tokenize_case_insensitive_keywords(void) {
    const char* input = "select SELECT SeLeCt";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    for (int i = 0; i < 3; i++) {
        Token* token = tokenizer_next_token(tokenizer);
        TEST_ASSERT_EQUAL(TOKEN_SELECT, token->type);
        token_free(token);
    }

    tokenizer_free(tokenizer);
}

void test_tokenize_peek_token(void) {
    const char* input = "SELECT * FROM users";
    Tokenizer* tokenizer = NULL;
    tokenizer_init(input, &tokenizer);

    // Peek should not consume
    Token* peek1 = tokenizer_peek_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_SELECT, peek1->type);
    token_free(peek1);

    Token* peek2 = tokenizer_peek_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_SELECT, peek2->type);
    token_free(peek2);

    // Now consume
    Token* token = tokenizer_next_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_SELECT, token->type);
    token_free(token);

    // Peek next token
    Token* peek3 = tokenizer_peek_token(tokenizer);
    TEST_ASSERT_EQUAL(TOKEN_ASTERISK, peek3->type);
    token_free(peek3);

    tokenizer_free(tokenizer);
}

/* ============================================================
 * Main Test Runner
 * ============================================================ */

int main(void) {
    UNITY_BEGIN();

    /* English Keywords */
    RUN_TEST(test_tokenize_english_select);
    RUN_TEST(test_tokenize_english_keywords);
    RUN_TEST(test_tokenize_english_types);
    RUN_TEST(test_tokenize_english_constraints);

    /* Korean Keywords */
    RUN_TEST(test_tokenize_korean_verbs);
    RUN_TEST(test_tokenize_korean_particles);
    RUN_TEST(test_tokenize_korean_nouns);
    RUN_TEST(test_tokenize_korean_types);
    RUN_TEST(test_tokenize_korean_constraints);

    /* Identifiers */
    RUN_TEST(test_tokenize_ascii_identifier);
    RUN_TEST(test_tokenize_korean_identifier);
    RUN_TEST(test_tokenize_mixed_identifier);

    /* Literals */
    RUN_TEST(test_tokenize_integer_literals);
    RUN_TEST(test_tokenize_string_literals);
    RUN_TEST(test_tokenize_korean_string_literals);

    /* Operators */
    RUN_TEST(test_tokenize_operators);

    /* Complete Statements */
    RUN_TEST(test_tokenize_english_select_statement);
    RUN_TEST(test_tokenize_korean_select_statement);
    RUN_TEST(test_tokenize_english_insert_statement);
    RUN_TEST(test_tokenize_korean_insert_statement);
    RUN_TEST(test_tokenize_english_create_table);
    RUN_TEST(test_tokenize_korean_create_table);

    /* P3.1: WHERE Keywords and Korean Logical Operators */
    RUN_TEST(test_tokenize_korean_logical_operators);
    RUN_TEST(test_tokenize_where_with_korean_logical_ops);

    /* P4.1: JOIN Keywords */
    RUN_TEST(test_tokenize_english_join_keywords);
    RUN_TEST(test_tokenize_join_case_insensitive);
    RUN_TEST(test_tokenize_korean_join_keywords);
    RUN_TEST(test_tokenize_korean_join_variant1);
    RUN_TEST(test_tokenize_korean_join_variant2);
    RUN_TEST(test_tokenize_korean_join_variant3);
    RUN_TEST(test_tokenize_korean_join_variant4);
    RUN_TEST(test_tokenize_english_join_statement);
    RUN_TEST(test_tokenize_korean_join_statement_variant1);
    RUN_TEST(test_tokenize_join_mixed_variants);

    /* Edge Cases */
    RUN_TEST(test_tokenize_empty_input);
    RUN_TEST(test_tokenize_whitespace_only);
    RUN_TEST(test_tokenize_case_insensitive_keywords);
    RUN_TEST(test_tokenize_peek_token);

    return UNITY_END();
}
