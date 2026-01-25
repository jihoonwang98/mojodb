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
 * Test Cases: Actual Parsing - CREATE TABLE
 * ============================================================ */

void test_parse_english_create_table_simple(void) {
    Parser* parser = NULL;
    parser_init("CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_CREATE_TABLE, ast->type);

    CreateTableNode* create = (CreateTableNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", create->table_name);
    TEST_ASSERT_EQUAL(2, create->column_count);

    // First column: id INTEGER PRIMARY KEY
    TEST_ASSERT_EQUAL_STRING("id", create->columns[0].column_name);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, create->columns[0].type);
    TEST_ASSERT_TRUE(create->columns[0].is_primary_key);

    // Second column: name TEXT
    TEST_ASSERT_EQUAL_STRING("name", create->columns[1].column_name);
    TEST_ASSERT_EQUAL(TYPE_TEXT, create->columns[1].type);
    TEST_ASSERT_FALSE(create->columns[1].is_primary_key);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_create_table_simple(void) {
    Parser* parser = NULL;
    parser_init("users 테이블 생성 (id 정수 기본 키, name 문자열)", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_CREATE_TABLE, ast->type);

    CreateTableNode* create = (CreateTableNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", create->table_name);
    TEST_ASSERT_EQUAL(2, create->column_count);

    // First column: id 정수 기본 키
    TEST_ASSERT_EQUAL_STRING("id", create->columns[0].column_name);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, create->columns[0].type);
    TEST_ASSERT_TRUE(create->columns[0].is_primary_key);

    // Second column: name 문자열
    TEST_ASSERT_EQUAL_STRING("name", create->columns[1].column_name);
    TEST_ASSERT_EQUAL(TYPE_TEXT, create->columns[1].type);
    TEST_ASSERT_FALSE(create->columns[1].is_primary_key);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_create_table_korean_table_name(void) {
    Parser* parser = NULL;
    parser_init("사용자 테이블 생성 (아이디 정수 기본 키, 이름 문자열)", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_CREATE_TABLE, ast->type);

    CreateTableNode* create = (CreateTableNode*)ast;
    TEST_ASSERT_EQUAL_STRING("사용자", create->table_name);
    TEST_ASSERT_EQUAL(2, create->column_count);
    TEST_ASSERT_EQUAL_STRING("아이디", create->columns[0].column_name);
    TEST_ASSERT_EQUAL_STRING("이름", create->columns[1].column_name);

    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * Test Cases: Actual Parsing - INSERT
 * ============================================================ */

void test_parse_english_insert_simple(void) {
    Parser* parser = NULL;
    parser_init("INSERT INTO users VALUES (1, 'Alice');", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_INSERT, ast->type);

    InsertNode* insert = (InsertNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", insert->table_name);
    TEST_ASSERT_EQUAL(2, insert->value_count);
    TEST_ASSERT_NULL(insert->columns); // No column list = all columns

    // First value: 1 (integer)
    TEST_ASSERT_EQUAL(TYPE_INTEGER, insert->values[0]->type);
    TEST_ASSERT_EQUAL(1, insert->values[0]->data.integer_value);

    // Second value: 'Alice' (text)
    TEST_ASSERT_EQUAL(TYPE_TEXT, insert->values[1]->type);
    TEST_ASSERT_EQUAL_STRING("Alice", insert->values[1]->data.text_value);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_insert_simple(void) {
    Parser* parser = NULL;
    parser_init("users에 (1, 'Alice') 삽입", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_INSERT, ast->type);

    InsertNode* insert = (InsertNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", insert->table_name);
    TEST_ASSERT_EQUAL(2, insert->value_count);

    // First value: 1 (integer)
    TEST_ASSERT_EQUAL(TYPE_INTEGER, insert->values[0]->type);
    TEST_ASSERT_EQUAL(1, insert->values[0]->data.integer_value);

    // Second value: 'Alice' (text)
    TEST_ASSERT_EQUAL(TYPE_TEXT, insert->values[1]->type);
    TEST_ASSERT_EQUAL_STRING("Alice", insert->values[1]->data.text_value);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_insert_korean_string(void) {
    Parser* parser = NULL;
    parser_init("사용자에 (1, '홍길동') 삽입", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_INSERT, ast->type);

    InsertNode* insert = (InsertNode*)ast;
    TEST_ASSERT_EQUAL_STRING("사용자", insert->table_name);
    TEST_ASSERT_EQUAL(2, insert->value_count);

    // Korean string literal
    TEST_ASSERT_EQUAL(TYPE_TEXT, insert->values[1]->type);
    TEST_ASSERT_EQUAL_STRING("홍길동", insert->values[1]->data.text_value);

    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * Test Cases: Actual Parsing - SELECT
 * ============================================================ */

void test_parse_english_select_all(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);

    SelectNode* select = (SelectNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", select->table_name);
    TEST_ASSERT_NULL(select->columns); // * means all columns
    TEST_ASSERT_EQUAL(0, select->column_count);
    TEST_ASSERT_NULL(select->where); // No WHERE clause

    ast_free(ast);
    parser_free(parser);
}

void test_parse_english_select_columns(void) {
    Parser* parser = NULL;
    parser_init("SELECT id, name FROM users;", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);

    SelectNode* select = (SelectNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", select->table_name);
    TEST_ASSERT_NOT_NULL(select->columns);
    TEST_ASSERT_EQUAL(2, select->column_count);
    TEST_ASSERT_EQUAL_STRING("id", select->columns[0]);
    TEST_ASSERT_EQUAL_STRING("name", select->columns[1]);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_select_all(void) {
    Parser* parser = NULL;
    parser_init("users에서 모든 컬럼 조회", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);

    SelectNode* select = (SelectNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", select->table_name);
    TEST_ASSERT_NULL(select->columns); // 모든 컬럼 = all columns
    TEST_ASSERT_EQUAL(0, select->column_count);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_select_columns(void) {
    Parser* parser = NULL;
    parser_init("users에서 id, name 조회", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);

    SelectNode* select = (SelectNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", select->table_name);
    TEST_ASSERT_NOT_NULL(select->columns);
    TEST_ASSERT_EQUAL(2, select->column_count);
    TEST_ASSERT_EQUAL_STRING("id", select->columns[0]);
    TEST_ASSERT_EQUAL_STRING("name", select->columns[1]);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_select_korean_table(void) {
    Parser* parser = NULL;
    parser_init("사용자에서 아이디, 이름 조회", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);

    SelectNode* select = (SelectNode*)ast;
    TEST_ASSERT_EQUAL_STRING("사용자", select->table_name);
    TEST_ASSERT_EQUAL(2, select->column_count);
    TEST_ASSERT_EQUAL_STRING("아이디", select->columns[0]);
    TEST_ASSERT_EQUAL_STRING("이름", select->columns[1]);

    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * Test Cases: UPDATE Parser (English)
 * ============================================================ */

void test_parse_english_update_with_where(void) {
    Parser* parser = NULL;
    parser_init("UPDATE users SET name = 'Bob' WHERE id = 1;", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_UPDATE, ast->type);

    UpdateNode* update = (UpdateNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", update->table_name);
    TEST_ASSERT_EQUAL_STRING("name", update->column_name);
    TEST_ASSERT_NOT_NULL(update->new_value);
    TEST_ASSERT_EQUAL(TYPE_TEXT, update->new_value->type);
    TEST_ASSERT_EQUAL_STRING("Bob", update->new_value->data.text_value);

    // WHERE clause is now an AST node (CONDITION)
    TEST_ASSERT_NOT_NULL(update->where);
    TEST_ASSERT_EQUAL(AST_CONDITION, update->where->type);
    ConditionNode* cond = (ConditionNode*)update->where;
    TEST_ASSERT_EQUAL(TOKEN_EQUALS, cond->operator);

    // Left operand: IDENTIFIER "id"
    TEST_ASSERT_EQUAL(AST_IDENTIFIER, cond->left_operand->type);
    IdentifierNode* id_node = (IdentifierNode*)cond->left_operand;
    TEST_ASSERT_EQUAL_STRING("id", id_node->name);

    // Right operand: LITERAL 1
    TEST_ASSERT_EQUAL(AST_LITERAL, cond->right_operand->type);
    LiteralNode* lit_node = (LiteralNode*)cond->right_operand;
    TEST_ASSERT_EQUAL(TYPE_INTEGER, lit_node->value->type);
    TEST_ASSERT_EQUAL(1, lit_node->value->data.integer_value);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_english_update_without_where(void) {
    Parser* parser = NULL;
    parser_init("UPDATE users SET age = 30;", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_UPDATE, ast->type);

    UpdateNode* update = (UpdateNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", update->table_name);
    TEST_ASSERT_EQUAL_STRING("age", update->column_name);
    TEST_ASSERT_NOT_NULL(update->new_value);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, update->new_value->type);
    TEST_ASSERT_EQUAL(30, update->new_value->data.integer_value);
    TEST_ASSERT_NULL(update->where);

    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * Test Cases: DELETE Parser (English)
 * ============================================================ */

void test_parse_english_delete_with_where(void) {
    Parser* parser = NULL;
    parser_init("DELETE FROM users WHERE id = 1;", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_DELETE, ast->type);

    DeleteNode* del = (DeleteNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", del->table_name);

    // WHERE clause is now an AST node (CONDITION)
    TEST_ASSERT_NOT_NULL(del->where);
    TEST_ASSERT_EQUAL(AST_CONDITION, del->where->type);
    ConditionNode* cond = (ConditionNode*)del->where;
    TEST_ASSERT_EQUAL(TOKEN_EQUALS, cond->operator);

    // Left operand: IDENTIFIER "id"
    TEST_ASSERT_EQUAL(AST_IDENTIFIER, cond->left_operand->type);
    IdentifierNode* id_node = (IdentifierNode*)cond->left_operand;
    TEST_ASSERT_EQUAL_STRING("id", id_node->name);

    // Right operand: LITERAL 1
    TEST_ASSERT_EQUAL(AST_LITERAL, cond->right_operand->type);
    LiteralNode* lit_node = (LiteralNode*)cond->right_operand;
    TEST_ASSERT_EQUAL(TYPE_INTEGER, lit_node->value->type);
    TEST_ASSERT_EQUAL(1, lit_node->value->data.integer_value);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_english_delete_without_where(void) {
    Parser* parser = NULL;
    parser_init("DELETE FROM users;", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_DELETE, ast->type);

    DeleteNode* del = (DeleteNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", del->table_name);
    TEST_ASSERT_NULL(del->where);

    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * Test Cases: UPDATE Parser (Korean)
 * ============================================================ */

void test_parse_korean_update_with_것(void) {
    Parser* parser = NULL;
    parser_init("users에서 id가 1인 것의 name을 'Bob'으로 수정", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_UPDATE, ast->type);

    UpdateNode* update = (UpdateNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", update->table_name);
    TEST_ASSERT_EQUAL_STRING("name", update->column_name);
    TEST_ASSERT_NOT_NULL(update->new_value);
    TEST_ASSERT_EQUAL(TYPE_TEXT, update->new_value->type);
    TEST_ASSERT_EQUAL_STRING("Bob", update->new_value->data.text_value);

    // WHERE clause is now an AST node (CONDITION)
    TEST_ASSERT_NOT_NULL(update->where);
    TEST_ASSERT_EQUAL(AST_CONDITION, update->where->type);
    ConditionNode* cond = (ConditionNode*)update->where;

    // Left operand: IDENTIFIER "id"
    TEST_ASSERT_EQUAL(AST_IDENTIFIER, cond->left_operand->type);
    IdentifierNode* id_node = (IdentifierNode*)cond->left_operand;
    TEST_ASSERT_EQUAL_STRING("id", id_node->name);

    // Right operand: LITERAL 1
    TEST_ASSERT_EQUAL(AST_LITERAL, cond->right_operand->type);
    LiteralNode* lit_node = (LiteralNode*)cond->right_operand;
    TEST_ASSERT_EQUAL(TYPE_INTEGER, lit_node->value->type);
    TEST_ASSERT_EQUAL(1, lit_node->value->data.integer_value);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_update_with_컬럼(void) {
    Parser* parser = NULL;
    parser_init("users에서 id가 1인 컬럼의 name을 'Alice'로 수정", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_UPDATE, ast->type);

    UpdateNode* update = (UpdateNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", update->table_name);
    TEST_ASSERT_EQUAL_STRING("name", update->column_name);
    TEST_ASSERT_NOT_NULL(update->new_value);
    TEST_ASSERT_EQUAL(TYPE_TEXT, update->new_value->type);
    TEST_ASSERT_EQUAL_STRING("Alice", update->new_value->data.text_value);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_update_without_marker(void) {
    Parser* parser = NULL;
    parser_init("users에서 id가 2인 의 age를 25로 수정", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_UPDATE, ast->type);

    UpdateNode* update = (UpdateNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", update->table_name);
    TEST_ASSERT_EQUAL_STRING("age", update->column_name);
    TEST_ASSERT_NOT_NULL(update->new_value);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, update->new_value->type);
    TEST_ASSERT_EQUAL(25, update->new_value->data.integer_value);

    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * Test Cases: DELETE Parser (Korean)
 * ============================================================ */

void test_parse_korean_delete_with_것(void) {
    Parser* parser = NULL;
    parser_init("users에서 id가 1인 것 삭제", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_DELETE, ast->type);

    DeleteNode* del = (DeleteNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", del->table_name);

    // WHERE clause is now an AST node (CONDITION)
    TEST_ASSERT_NOT_NULL(del->where);
    TEST_ASSERT_EQUAL(AST_CONDITION, del->where->type);
    ConditionNode* cond = (ConditionNode*)del->where;

    // Left operand: IDENTIFIER "id"
    TEST_ASSERT_EQUAL(AST_IDENTIFIER, cond->left_operand->type);
    IdentifierNode* id_node = (IdentifierNode*)cond->left_operand;
    TEST_ASSERT_EQUAL_STRING("id", id_node->name);

    // Right operand: LITERAL 1
    TEST_ASSERT_EQUAL(AST_LITERAL, cond->right_operand->type);
    LiteralNode* lit_node = (LiteralNode*)cond->right_operand;
    TEST_ASSERT_EQUAL(TYPE_INTEGER, lit_node->value->type);
    TEST_ASSERT_EQUAL(1, lit_node->value->data.integer_value);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_delete_with_컬럼(void) {
    Parser* parser = NULL;
    parser_init("users에서 age가 30인 컬럼 삭제", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_DELETE, ast->type);

    DeleteNode* del = (DeleteNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", del->table_name);

    // WHERE clause is now an AST node (CONDITION)
    TEST_ASSERT_NOT_NULL(del->where);
    TEST_ASSERT_EQUAL(AST_CONDITION, del->where->type);
    ConditionNode* cond = (ConditionNode*)del->where;

    // Left operand: IDENTIFIER "age"
    TEST_ASSERT_EQUAL(AST_IDENTIFIER, cond->left_operand->type);
    IdentifierNode* id_node = (IdentifierNode*)cond->left_operand;
    TEST_ASSERT_EQUAL_STRING("age", id_node->name);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_delete_without_marker(void) {
    Parser* parser = NULL;
    parser_init("users에서 status가 0인 삭제", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_DELETE, ast->type);

    DeleteNode* del = (DeleteNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", del->table_name);
    TEST_ASSERT_NOT_NULL(del->where);

    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * Test Cases: P3.3 - WHERE Clause Parsing (English)
 * ============================================================ */

void test_parse_where_simple_equals(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users WHERE id = 100;", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    TEST_ASSERT_EQUAL(AST_CONDITION, select->where->type);

    ConditionNode* cond = (ConditionNode*)select->where;
    TEST_ASSERT_EQUAL(AST_IDENTIFIER, cond->left_operand->type);
    TEST_ASSERT_EQUAL(TOKEN_EQUALS, cond->operator);
    TEST_ASSERT_EQUAL(AST_LITERAL, cond->right_operand->type);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_where_all_operators(void) {
    const char* queries[] = {
        "SELECT * FROM t WHERE a = 1;",
        "SELECT * FROM t WHERE a != 2;",
        "SELECT * FROM t WHERE a < 3;",
        "SELECT * FROM t WHERE a > 4;",
        "SELECT * FROM t WHERE a <= 5;",
        "SELECT * FROM t WHERE a >= 6;",
    };

    TokenType expected_ops[] = {
        TOKEN_EQUALS, TOKEN_NE, TOKEN_LT,
        TOKEN_GT, TOKEN_LE, TOKEN_GE
    };

    for (int i = 0; i < 6; i++) {
        Parser* parser = NULL;
        parser_init(queries[i], &parser);

        ASTNode* ast = parser_parse(parser);
        SelectNode* select = (SelectNode*)ast;

        TEST_ASSERT_NOT_NULL(select->where);
        TEST_ASSERT_EQUAL(AST_CONDITION, select->where->type);

        ConditionNode* cond = (ConditionNode*)select->where;
        TEST_ASSERT_EQUAL(expected_ops[i], cond->operator);

        ast_free(ast);
        parser_free(parser);
    }
}

void test_parse_where_text_literal(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users WHERE name = 'Alice';", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    ConditionNode* cond = (ConditionNode*)select->where;

    // Right operand should be TEXT literal
    TEST_ASSERT_EQUAL(AST_LITERAL, cond->right_operand->type);
    LiteralNode* lit = (LiteralNode*)cond->right_operand;
    TEST_ASSERT_EQUAL(TYPE_TEXT, lit->value->type);
    TEST_ASSERT_EQUAL_STRING("Alice", lit->value->data.text_value);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_where_and_operator(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users WHERE age >= 18 AND name != 'Bob';", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, select->where->type);

    LogicalOpNode* logical = (LogicalOpNode*)select->where;
    TEST_ASSERT_EQUAL(TOKEN_AND, logical->operator);
    TEST_ASSERT_EQUAL(AST_CONDITION, logical->left_condition->type);
    TEST_ASSERT_EQUAL(AST_CONDITION, logical->right_condition->type);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_where_or_operator(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users WHERE x < 5 OR y > 10;", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, select->where->type);

    LogicalOpNode* logical = (LogicalOpNode*)select->where;
    TEST_ASSERT_EQUAL(TOKEN_OR, logical->operator);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_where_precedence(void) {
    // a = 1 OR b = 2 AND c = 3  should parse as  a = 1 OR (b = 2 AND c = 3)
    Parser* parser = NULL;
    parser_init("SELECT * FROM t WHERE a = 1 OR b = 2 AND c = 3;", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, select->where->type);

    LogicalOpNode* or_node = (LogicalOpNode*)select->where;
    TEST_ASSERT_EQUAL(TOKEN_OR, or_node->operator);

    // Left should be: a = 1
    TEST_ASSERT_EQUAL(AST_CONDITION, or_node->left_condition->type);

    // Right should be: b = 2 AND c = 3
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, or_node->right_condition->type);
    LogicalOpNode* and_node = (LogicalOpNode*)or_node->right_condition;
    TEST_ASSERT_EQUAL(TOKEN_AND, and_node->operator);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_where_complex(void) {
    // (a > 1 AND b < 5) OR (c = 10 AND d != 20)
    Parser* parser = NULL;
    parser_init("SELECT * FROM t WHERE a > 1 AND b < 5 OR c = 10 AND d != 20;", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, select->where->type);

    // Top level is OR
    LogicalOpNode* or_node = (LogicalOpNode*)select->where;
    TEST_ASSERT_EQUAL(TOKEN_OR, or_node->operator);

    // Both sides are AND nodes
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, or_node->left_condition->type);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, or_node->right_condition->type);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_where_error_missing_operand(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users WHERE age =;", &parser);

    ASTNode* ast = parser_parse(parser);

    // Should have error
    TEST_ASSERT_NULL(ast);
    TEST_ASSERT_TRUE(parser->error_count > 0);

    parser_free(parser);
}

void test_parse_where_error_invalid_operator(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users WHERE age + 20;", &parser);

    ASTNode* ast = parser_parse(parser);

    // Should have error (+ is not a valid comparison operator)
    TEST_ASSERT_NULL(ast);
    TEST_ASSERT_TRUE(parser->error_count > 0);

    parser_free(parser);
}

void test_parse_select_without_where(void) {
    Parser* parser = NULL;
    parser_init("SELECT * FROM users;", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    // WHERE should be NULL (no WHERE clause)
    TEST_ASSERT_NULL(select->where);

    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * Test Cases: P3.4 - WHERE Clause Parsing (Korean)
 * ============================================================ */

void test_parse_korean_where_simple_equals(void) {
    Parser* parser = NULL;
    parser_init("users에서 id = 100인 모든 컬럼 조회", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    TEST_ASSERT_EQUAL(AST_CONDITION, select->where->type);

    ConditionNode* cond = (ConditionNode*)select->where;
    TEST_ASSERT_EQUAL(AST_IDENTIFIER, cond->left_operand->type);
    TEST_ASSERT_EQUAL(TOKEN_EQUALS, cond->operator);
    TEST_ASSERT_EQUAL(AST_LITERAL, cond->right_operand->type);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_where_all_operators(void) {
    const char* queries[] = {
        "t에서 a = 1인 모든 컬럼 조회",
        "t에서 a != 2인 모든 컬럼 조회",
        "t에서 a < 3인 모든 컬럼 조회",
        "t에서 a > 4인 모든 컬럼 조회",
        "t에서 a <= 5인 모든 컬럼 조회",
        "t에서 a >= 6인 모든 컬럼 조회",
    };

    TokenType expected_ops[] = {
        TOKEN_EQUALS, TOKEN_NE, TOKEN_LT,
        TOKEN_GT, TOKEN_LE, TOKEN_GE
    };

    for (int i = 0; i < 6; i++) {
        Parser* parser = NULL;
        parser_init(queries[i], &parser);

        ASTNode* ast = parser_parse(parser);
        SelectNode* select = (SelectNode*)ast;

        TEST_ASSERT_NOT_NULL(select->where);
        TEST_ASSERT_EQUAL(AST_CONDITION, select->where->type);

        ConditionNode* cond = (ConditionNode*)select->where;
        TEST_ASSERT_EQUAL(expected_ops[i], cond->operator);

        ast_free(ast);
        parser_free(parser);
    }
}

void test_parse_korean_where_text_literal(void) {
    Parser* parser = NULL;
    parser_init("users에서 name = 'Alice'인 모든 컬럼 조회", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    ConditionNode* cond = (ConditionNode*)select->where;

    TEST_ASSERT_EQUAL(AST_LITERAL, cond->right_operand->type);
    LiteralNode* lit = (LiteralNode*)cond->right_operand;
    TEST_ASSERT_EQUAL(TYPE_TEXT, lit->value->type);
    TEST_ASSERT_EQUAL_STRING("Alice", lit->value->data.text_value);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_where_and_operator(void) {
    Parser* parser = NULL;
    parser_init("users에서 age >= 18 그리고 name != 'Bob'인 모든 컬럼 조회", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, select->where->type);

    LogicalOpNode* logical = (LogicalOpNode*)select->where;
    TEST_ASSERT_EQUAL(TOKEN_그리고, logical->operator);  // Korean token!
    TEST_ASSERT_EQUAL(AST_CONDITION, logical->left_condition->type);
    TEST_ASSERT_EQUAL(AST_CONDITION, logical->right_condition->type);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_where_or_operator(void) {
    Parser* parser = NULL;
    parser_init("users에서 x < 5 또는 y > 10인 모든 컬럼 조회", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, select->where->type);

    LogicalOpNode* logical = (LogicalOpNode*)select->where;
    TEST_ASSERT_EQUAL(TOKEN_또는, logical->operator);  // Korean token!

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_where_precedence(void) {
    // a = 1 또는 b = 2 그리고 c = 3인  should parse as  a = 1 또는 (b = 2 그리고 c = 3)
    Parser* parser = NULL;
    parser_init("t에서 a = 1 또는 b = 2 그리고 c = 3인 모든 컬럼 조회", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, select->where->type);

    LogicalOpNode* or_node = (LogicalOpNode*)select->where;
    TEST_ASSERT_EQUAL(TOKEN_또는, or_node->operator);

    // Left should be: a = 1
    TEST_ASSERT_EQUAL(AST_CONDITION, or_node->left_condition->type);

    // Right should be: b = 2 그리고 c = 3
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, or_node->right_condition->type);
    LogicalOpNode* and_node = (LogicalOpNode*)or_node->right_condition;
    TEST_ASSERT_EQUAL(TOKEN_그리고, and_node->operator);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_where_complex(void) {
    // (a > 1 그리고 b < 5) 또는 (c = 10 그리고 d != 20)인
    Parser* parser = NULL;
    parser_init("t에서 a > 1 그리고 b < 5 또는 c = 10 그리고 d != 20인 모든 컬럼 조회", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    TEST_ASSERT_NOT_NULL(select->where);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, select->where->type);

    // Top level is OR
    LogicalOpNode* or_node = (LogicalOpNode*)select->where;
    TEST_ASSERT_EQUAL(TOKEN_또는, or_node->operator);

    // Both sides are AND nodes
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, or_node->left_condition->type);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, or_node->right_condition->type);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_update_with_where_complex(void) {
    Parser* parser = NULL;
    parser_init("users에서 age > 20 그리고 status = 1인 것의 name을 'Updated'로 수정", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_UPDATE, ast->type);

    UpdateNode* update = (UpdateNode*)ast;
    TEST_ASSERT_NOT_NULL(update->where);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, update->where->type);

    LogicalOpNode* logical = (LogicalOpNode*)update->where;
    TEST_ASSERT_EQUAL(TOKEN_그리고, logical->operator);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_delete_with_where_complex(void) {
    Parser* parser = NULL;
    parser_init("users에서 score < 50 또는 active = 0인 것 삭제", &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_DELETE, ast->type);

    DeleteNode* del = (DeleteNode*)ast;
    TEST_ASSERT_NOT_NULL(del->where);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, del->where->type);

    LogicalOpNode* logical = (LogicalOpNode*)del->where;
    TEST_ASSERT_EQUAL(TOKEN_또는, logical->operator);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_korean_select_without_where(void) {
    Parser* parser = NULL;
    parser_init("users에서 모든 컬럼 조회", &parser);

    ASTNode* ast = parser_parse(parser);
    SelectNode* select = (SelectNode*)ast;

    // WHERE should be NULL (no WHERE clause)
    TEST_ASSERT_NULL(select->where);

    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * Test Cases: P4.3 - JOIN Clause (English)
 * ============================================================ */

void test_parse_english_inner_join_basic(void) {
    const char* sql = "SELECT * FROM users INNER JOIN orders ON users.id = orders.user_id";

    Parser* parser = NULL;
    parser_init(sql, &parser);

    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);

    SelectNode* select = (SelectNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", select->table_name);
    TEST_ASSERT_NOT_NULL(select->join_clause);

    // Verify JOIN
    JoinClauseNode* join = select->join_clause;
    TEST_ASSERT_EQUAL(AST_JOIN_CLAUSE, join->type);
    TEST_ASSERT_EQUAL_STRING("orders", join->table_name);
    TEST_ASSERT_NOT_NULL(join->on_condition);
    TEST_ASSERT_NULL(join->next);  // No additional JOINs

    // Verify ON condition: users.id = orders.user_id
    ConditionNode* cond = (ConditionNode*)join->on_condition;
    TEST_ASSERT_EQUAL(AST_CONDITION, cond->type);
    TEST_ASSERT_EQUAL(TOKEN_EQUALS, cond->operator);

    // Left operand: users.id
    QualifiedIdentifierNode* left = (QualifiedIdentifierNode*)cond->left_operand;
    TEST_ASSERT_EQUAL(AST_QUALIFIED_IDENTIFIER, left->type);
    TEST_ASSERT_EQUAL_STRING("users", left->table_name);
    TEST_ASSERT_EQUAL_STRING("id", left->column_name);

    // Right operand: orders.user_id
    QualifiedIdentifierNode* right = (QualifiedIdentifierNode*)cond->right_operand;
    TEST_ASSERT_EQUAL(AST_QUALIFIED_IDENTIFIER, right->type);
    TEST_ASSERT_EQUAL_STRING("orders", right->table_name);
    TEST_ASSERT_EQUAL_STRING("user_id", right->column_name);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_english_join_concise(void) {
    const char* sql = "SELECT * FROM users JOIN orders ON users.id = orders.user_id";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;

    // Should work the same as INNER JOIN
    TEST_ASSERT_NOT_NULL(select->join_clause);
    TEST_ASSERT_EQUAL_STRING("orders", select->join_clause->table_name);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_english_join_with_projection(void) {
    const char* sql = "SELECT users.name, orders.amount FROM users JOIN orders ON users.id = orders.user_id";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;

    // Verify column projection (qualified columns)
    TEST_ASSERT_EQUAL(2, select->column_count);
    TEST_ASSERT_EQUAL_STRING("users.name", select->columns[0]);
    TEST_ASSERT_EQUAL_STRING("orders.amount", select->columns[1]);

    // Verify JOIN exists
    TEST_ASSERT_NOT_NULL(select->join_clause);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_english_join_with_where(void) {
    const char* sql = "SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 20";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;

    // Verify JOIN
    TEST_ASSERT_NOT_NULL(select->join_clause);
    TEST_ASSERT_EQUAL_STRING("orders", select->join_clause->table_name);

    // Verify WHERE (should exist after JOIN)
    TEST_ASSERT_NOT_NULL(select->where);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_english_join_complex_on(void) {
    const char* sql = "SELECT * FROM users JOIN orders ON users.id = orders.user_id AND orders.amount > 100";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;

    JoinClauseNode* join = select->join_clause;
    TEST_ASSERT_NOT_NULL(join);

    // ON condition should be LOGICAL_OP (AND)
    LogicalOpNode* logical = (LogicalOpNode*)join->on_condition;
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, logical->type);
    TEST_ASSERT_EQUAL(TOKEN_AND, logical->operator);

    // Left: users.id = orders.user_id
    TEST_ASSERT_EQUAL(AST_CONDITION, logical->left_condition->type);

    // Right: orders.amount > 100
    TEST_ASSERT_EQUAL(AST_CONDITION, logical->right_condition->type);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_english_multiple_joins(void) {
    const char* sql = "SELECT * FROM users "
                      "JOIN orders ON users.id = orders.user_id "
                      "JOIN products ON orders.product_id = products.id";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;

    JoinClauseNode* join1 = select->join_clause;
    TEST_ASSERT_NOT_NULL(join1);
    TEST_ASSERT_EQUAL_STRING("orders", join1->table_name);

    // Second JOIN in chain
    JoinClauseNode* join2 = join1->next;
    TEST_ASSERT_NOT_NULL(join2);
    TEST_ASSERT_EQUAL_STRING("products", join2->table_name);

    // No third JOIN
    TEST_ASSERT_NULL(join2->next);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_qualified_identifier(void) {
    const char* sql = "SELECT users.name FROM users";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;

    // Column should be "users.name"
    TEST_ASSERT_EQUAL(1, select->column_count);
    TEST_ASSERT_EQUAL_STRING("users.name", select->columns[0]);

    ast_free(ast);
    parser_free(parser);
}

void test_parse_english_join_missing_on(void) {
    const char* sql = "SELECT * FROM users JOIN orders";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    // Should fail to parse
    TEST_ASSERT_NULL(ast);
    TEST_ASSERT_TRUE(parser_has_errors(parser));

    parser_free(parser);
}

void test_parse_english_join_missing_table(void) {
    const char* sql = "SELECT * FROM users JOIN";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NULL(ast);
    TEST_ASSERT_TRUE(parser_has_errors(parser));

    parser_free(parser);
}

void test_parse_english_join_invalid_condition(void) {
    const char* sql = "SELECT * FROM users JOIN orders ON";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NULL(ast);
    TEST_ASSERT_TRUE(parser_has_errors(parser));

    parser_free(parser);
}

/* ============================================================
 * Test Cases: P4.4 - JOIN Clause (Korean)
 * ============================================================ */

// 1. Pure Korean (Concise): 결합하여
void test_parse_korean_join_concise(void) {
    const char* sql = "users에서 users와 orders를 users.id = orders.user_id로 결합하여 모든 컬럼 조회";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);

    SelectNode* select = (SelectNode*)ast;
    TEST_ASSERT_EQUAL_STRING("users", select->table_name);
    TEST_ASSERT_NOT_NULL(select->join_clause);

    JoinClauseNode* join = select->join_clause;
    TEST_ASSERT_EQUAL_STRING("orders", join->table_name);
    TEST_ASSERT_NOT_NULL(join->on_condition);
    TEST_ASSERT_NULL(join->next);

    ast_free(ast);
    parser_free(parser);
}

// 2. Pure Korean (Explicit): 내부결합하여
void test_parse_korean_join_explicit(void) {
    const char* sql = "users에서 users와 orders를 users.id = orders.user_id로 내부결합하여 모든 컬럼 조회";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;

    // Should generate identical AST to 결합하여
    TEST_ASSERT_NOT_NULL(select->join_clause);
    TEST_ASSERT_EQUAL_STRING("orders", select->join_clause->table_name);

    ast_free(ast);
    parser_free(parser);
}

// 3. English Keywords (Explicit): INNER JOIN하여
void test_parse_korean_join_inner_join_keyword(void) {
    const char* sql = "users에서 users와 orders를 users.id = orders.user_id로 INNER JOIN하여 모든 컬럼 조회";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;
    TEST_ASSERT_NOT_NULL(select->join_clause);

    ast_free(ast);
    parser_free(parser);
}

// 4. English Keywords (Concise): JOIN하여
void test_parse_korean_join_join_keyword(void) {
    const char* sql = "users에서 users와 orders를 users.id = orders.user_id로 JOIN하여 모든 컬럼 조회";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;
    TEST_ASSERT_NOT_NULL(select->join_clause);

    ast_free(ast);
    parser_free(parser);
}

// 5. JOIN with column projection
void test_parse_korean_join_with_projection(void) {
    const char* sql = "users에서 users와 orders를 users.id = orders.user_id로 결합하여 users.name, orders.amount 조회";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;

    // Verify qualified columns
    TEST_ASSERT_EQUAL(2, select->column_count);
    TEST_ASSERT_EQUAL_STRING("users.name", select->columns[0]);
    TEST_ASSERT_EQUAL_STRING("orders.amount", select->columns[1]);

    TEST_ASSERT_NOT_NULL(select->join_clause);

    ast_free(ast);
    parser_free(parser);
}

// 6. JOIN with WHERE clause
void test_parse_korean_join_with_where(void) {
    const char* sql = "users에서 users와 orders를 users.id = orders.user_id로 결합하여 users.age > 20인 모든 컬럼 조회";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;

    // Verify JOIN
    TEST_ASSERT_NOT_NULL(select->join_clause);

    // Verify WHERE (uses "인" particle)
    TEST_ASSERT_NOT_NULL(select->where);

    ast_free(ast);
    parser_free(parser);
}

// 7. Complex ON condition (AND)
void test_parse_korean_join_complex_on(void) {
    const char* sql = "users에서 users와 orders를 users.id = orders.user_id AND orders.amount > 100로 결합하여 모든 컬럼 조회";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;

    JoinClauseNode* join = select->join_clause;
    TEST_ASSERT_NOT_NULL(join);

    // ON condition should be LOGICAL_OP
    LogicalOpNode* logical = (LogicalOpNode*)join->on_condition;
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, logical->type);
    TEST_ASSERT_EQUAL(TOKEN_AND, logical->operator);

    ast_free(ast);
    parser_free(parser);
}

// 8. Multiple JOINs (3 tables)
void test_parse_korean_multiple_joins(void) {
    const char* sql = "users에서 "
                      "users와 orders를 users.id = orders.user_id로 결합하여 "
                      "users와 products를 orders.product_id = products.id로 결합하여 "
                      "모든 컬럼 조회";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    SelectNode* select = (SelectNode*)ast;

    JoinClauseNode* join1 = select->join_clause;
    TEST_ASSERT_NOT_NULL(join1);
    TEST_ASSERT_EQUAL_STRING("orders", join1->table_name);

    // Second JOIN
    JoinClauseNode* join2 = join1->next;
    TEST_ASSERT_NOT_NULL(join2);
    TEST_ASSERT_EQUAL_STRING("products", join2->table_name);

    TEST_ASSERT_NULL(join2->next);

    ast_free(ast);
    parser_free(parser);
}

// 9. Error: Missing 로 particle
void test_parse_korean_join_missing_ro(void) {
    const char* sql = "users에서 users와 orders를 users.id = orders.user_id 결합하여 모든 컬럼 조회";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NULL(ast);
    TEST_ASSERT_TRUE(parser_has_errors(parser));

    parser_free(parser);
}

// 10. Error: Missing JOIN verb
void test_parse_korean_join_missing_verb(void) {
    const char* sql = "users에서 users와 orders를 users.id = orders.user_id로 모든 컬럼 조회";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NULL(ast);
    TEST_ASSERT_TRUE(parser_has_errors(parser));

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

    /* Actual Parsing Tests - CREATE TABLE */
    RUN_TEST(test_parse_english_create_table_simple);
    RUN_TEST(test_parse_korean_create_table_simple);
    RUN_TEST(test_parse_korean_create_table_korean_table_name);

    /* Actual Parsing Tests - INSERT */
    RUN_TEST(test_parse_english_insert_simple);
    RUN_TEST(test_parse_korean_insert_simple);
    RUN_TEST(test_parse_korean_insert_korean_string);

    /* Actual Parsing Tests - SELECT */
    RUN_TEST(test_parse_english_select_all);
    RUN_TEST(test_parse_english_select_columns);
    RUN_TEST(test_parse_korean_select_all);
    RUN_TEST(test_parse_korean_select_columns);
    RUN_TEST(test_parse_korean_select_korean_table);

    /* Actual Parsing Tests - UPDATE */
    RUN_TEST(test_parse_english_update_with_where);
    RUN_TEST(test_parse_english_update_without_where);
    RUN_TEST(test_parse_korean_update_with_것);
    RUN_TEST(test_parse_korean_update_with_컬럼);
    RUN_TEST(test_parse_korean_update_without_marker);

    /* Actual Parsing Tests - DELETE */
    RUN_TEST(test_parse_english_delete_with_where);
    RUN_TEST(test_parse_english_delete_without_where);
    RUN_TEST(test_parse_korean_delete_with_것);
    RUN_TEST(test_parse_korean_delete_with_컬럼);
    RUN_TEST(test_parse_korean_delete_without_marker);

    /* P3.3: WHERE Clause Parsing (English) */
    RUN_TEST(test_parse_where_simple_equals);
    RUN_TEST(test_parse_where_all_operators);
    RUN_TEST(test_parse_where_text_literal);
    RUN_TEST(test_parse_where_and_operator);
    RUN_TEST(test_parse_where_or_operator);
    RUN_TEST(test_parse_where_precedence);
    RUN_TEST(test_parse_where_complex);
    RUN_TEST(test_parse_where_error_missing_operand);
    RUN_TEST(test_parse_where_error_invalid_operator);
    RUN_TEST(test_parse_select_without_where);

    /* P3.4: Korean WHERE Clause Parsing */
    RUN_TEST(test_parse_korean_where_simple_equals);
    RUN_TEST(test_parse_korean_where_all_operators);
    RUN_TEST(test_parse_korean_where_text_literal);
    RUN_TEST(test_parse_korean_where_and_operator);
    RUN_TEST(test_parse_korean_where_or_operator);
    RUN_TEST(test_parse_korean_where_precedence);
    RUN_TEST(test_parse_korean_where_complex);
    RUN_TEST(test_parse_korean_update_with_where_complex);
    RUN_TEST(test_parse_korean_delete_with_where_complex);
    RUN_TEST(test_parse_korean_select_without_where);

    /* P4.3: JOIN Clause (English) */
    RUN_TEST(test_parse_english_inner_join_basic);
    RUN_TEST(test_parse_english_join_concise);
    RUN_TEST(test_parse_english_join_with_projection);
    RUN_TEST(test_parse_english_join_with_where);
    RUN_TEST(test_parse_english_join_complex_on);
    RUN_TEST(test_parse_english_multiple_joins);
    RUN_TEST(test_parse_qualified_identifier);
    RUN_TEST(test_parse_english_join_missing_on);
    RUN_TEST(test_parse_english_join_missing_table);
    RUN_TEST(test_parse_english_join_invalid_condition);

    /* P4.4: JOIN Clause (Korean) */
    RUN_TEST(test_parse_korean_join_concise);
    RUN_TEST(test_parse_korean_join_explicit);
    RUN_TEST(test_parse_korean_join_inner_join_keyword);
    RUN_TEST(test_parse_korean_join_join_keyword);
    RUN_TEST(test_parse_korean_join_with_projection);
    RUN_TEST(test_parse_korean_join_with_where);
    RUN_TEST(test_parse_korean_join_complex_on);
    RUN_TEST(test_parse_korean_multiple_joins);
    RUN_TEST(test_parse_korean_join_missing_ro);
    RUN_TEST(test_parse_korean_join_missing_verb);

    return UNITY_END();
}
