#define _POSIX_C_SOURCE 200809L
#include "unity.h"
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
 * Test Cases: Value
 * ============================================================ */

void test_value_create_integer(void) {
    Value* val = value_create_integer(42);
    TEST_ASSERT_NOT_NULL(val);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, val->type);
    TEST_ASSERT_EQUAL(42, val->data.integer_value);
    value_free(val);
}

void test_value_create_text(void) {
    Value* val = value_create_text("Hello");
    TEST_ASSERT_NOT_NULL(val);
    TEST_ASSERT_EQUAL(TYPE_TEXT, val->type);
    TEST_ASSERT_NOT_NULL(val->data.text_value);
    TEST_ASSERT_EQUAL_STRING("Hello", val->data.text_value);
    value_free(val);
}

void test_value_create_korean_text(void) {
    Value* val = value_create_text("안녕하세요");
    TEST_ASSERT_NOT_NULL(val);
    TEST_ASSERT_EQUAL(TYPE_TEXT, val->type);
    TEST_ASSERT_NOT_NULL(val->data.text_value);
    TEST_ASSERT_EQUAL_STRING("안녕하세요", val->data.text_value);
    value_free(val);
}

void test_value_free_null(void) {
    // Should not crash
    value_free(NULL);
}

/* ============================================================
 * Test Cases: ColumnDef
 * ============================================================ */

void test_column_def_create_integer(void) {
    ColumnDef* col = column_def_create("id", TYPE_INTEGER, true);
    TEST_ASSERT_NOT_NULL(col);
    TEST_ASSERT_EQUAL_STRING("id", col->column_name);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, col->type);
    TEST_ASSERT_TRUE(col->is_primary_key);
    column_def_free(col);
}

void test_column_def_create_text(void) {
    ColumnDef* col = column_def_create("name", TYPE_TEXT, false);
    TEST_ASSERT_NOT_NULL(col);
    TEST_ASSERT_EQUAL_STRING("name", col->column_name);
    TEST_ASSERT_EQUAL(TYPE_TEXT, col->type);
    TEST_ASSERT_FALSE(col->is_primary_key);
    column_def_free(col);
}

void test_column_def_create_korean_name(void) {
    ColumnDef* col = column_def_create("이름", TYPE_TEXT, false);
    TEST_ASSERT_NOT_NULL(col);
    TEST_ASSERT_EQUAL_STRING("이름", col->column_name);
    TEST_ASSERT_EQUAL(TYPE_TEXT, col->type);
    column_def_free(col);
}

void test_column_def_free_null(void) {
    // Should not crash
    column_def_free(NULL);
}

/* ============================================================
 * Test Cases: WhereClause
 * ============================================================ */

void test_where_clause_create_equals(void) {
    Value* val = value_create_integer(20);
    WhereClause* where = where_clause_create("age", TOKEN_EQUALS, val);
    TEST_ASSERT_NOT_NULL(where);
    TEST_ASSERT_EQUAL_STRING("age", where->column_name);
    TEST_ASSERT_EQUAL(TOKEN_EQUALS, where->operator);
    TEST_ASSERT_NOT_NULL(where->value);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, where->value->type);
    TEST_ASSERT_EQUAL(20, where->value->data.integer_value);
    where_clause_free(where);
}

void test_where_clause_create_gt(void) {
    Value* val = value_create_integer(18);
    WhereClause* where = where_clause_create("age", TOKEN_GT, val);
    TEST_ASSERT_NOT_NULL(where);
    TEST_ASSERT_EQUAL(TOKEN_GT, where->operator);
    TEST_ASSERT_EQUAL(18, where->value->data.integer_value);
    where_clause_free(where);
}

void test_where_clause_free_null(void) {
    // Should not crash
    where_clause_free(NULL);
}

/* ============================================================
 * Test Cases: CreateTableNode
 * ============================================================ */

void test_create_table_node_simple(void) {
    ColumnDef* columns = malloc(2 * sizeof(ColumnDef));
    columns[0].column_name = strdup("id");
    columns[0].type = TYPE_INTEGER;
    columns[0].is_primary_key = true;
    columns[1].column_name = strdup("name");
    columns[1].type = TYPE_TEXT;
    columns[1].is_primary_key = false;

    CreateTableNode* node = create_table_node_create("users", columns, 2);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_CREATE_TABLE, node->type);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);
    TEST_ASSERT_EQUAL(2, node->column_count);
    TEST_ASSERT_EQUAL_STRING("id", node->columns[0].column_name);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, node->columns[0].type);
    TEST_ASSERT_TRUE(node->columns[0].is_primary_key);
    TEST_ASSERT_EQUAL_STRING("name", node->columns[1].column_name);
    TEST_ASSERT_EQUAL(TYPE_TEXT, node->columns[1].type);
    TEST_ASSERT_FALSE(node->columns[1].is_primary_key);

    ast_free((ASTNode*)node);
}

void test_create_table_node_korean_table_name(void) {
    ColumnDef* columns = malloc(sizeof(ColumnDef));
    columns[0].column_name = strdup("id");
    columns[0].type = TYPE_INTEGER;
    columns[0].is_primary_key = true;

    CreateTableNode* node = create_table_node_create("사용자", columns, 1);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL_STRING("사용자", node->table_name);

    ast_free((ASTNode*)node);
}

/* ============================================================
 * Test Cases: InsertNode
 * ============================================================ */

void test_insert_node_all_columns(void) {
    Value** values = malloc(2 * sizeof(Value*));
    values[0] = value_create_integer(1);
    values[1] = value_create_text("Alice");

    InsertNode* node = insert_node_create("users", NULL, 0, values, 2);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_INSERT, node->type);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);
    TEST_ASSERT_NULL(node->columns);
    TEST_ASSERT_EQUAL(0, node->column_count);
    TEST_ASSERT_EQUAL(2, node->value_count);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, node->values[0]->type);
    TEST_ASSERT_EQUAL(1, node->values[0]->data.integer_value);
    TEST_ASSERT_EQUAL(TYPE_TEXT, node->values[1]->type);
    TEST_ASSERT_EQUAL_STRING("Alice", node->values[1]->data.text_value);

    ast_free((ASTNode*)node);
}

void test_insert_node_specific_columns(void) {
    char** columns = malloc(2 * sizeof(char*));
    columns[0] = strdup("name");
    columns[1] = strdup("age");

    Value** values = malloc(2 * sizeof(Value*));
    values[0] = value_create_text("Bob");
    values[1] = value_create_integer(30);

    InsertNode* node = insert_node_create("users", columns, 2, values, 2);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);
    TEST_ASSERT_NOT_NULL(node->columns);
    TEST_ASSERT_EQUAL(2, node->column_count);
    TEST_ASSERT_EQUAL_STRING("name", node->columns[0]);
    TEST_ASSERT_EQUAL_STRING("age", node->columns[1]);

    ast_free((ASTNode*)node);
}

/* ============================================================
 * Test Cases: SelectNode
 * ============================================================ */

void test_select_node_all_columns(void) {
    SelectNode* node = select_node_create(NULL, 0, "users", NULL);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_SELECT, node->type);
    TEST_ASSERT_NULL(node->columns);
    TEST_ASSERT_EQUAL(0, node->column_count);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);
    TEST_ASSERT_NULL(node->where);

    ast_free((ASTNode*)node);
}

void test_select_node_specific_columns(void) {
    char** columns = malloc(2 * sizeof(char*));
    columns[0] = strdup("id");
    columns[1] = strdup("name");

    SelectNode* node = select_node_create(columns, 2, "users", NULL);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_NOT_NULL(node->columns);
    TEST_ASSERT_EQUAL(2, node->column_count);
    TEST_ASSERT_EQUAL_STRING("id", node->columns[0]);
    TEST_ASSERT_EQUAL_STRING("name", node->columns[1]);

    ast_free((ASTNode*)node);
}

void test_select_node_with_where(void) {
    Value* val = value_create_integer(20);
    WhereClause* where = where_clause_create("age", TOKEN_GT, val);

    SelectNode* node = select_node_create(NULL, 0, "users", where);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_NOT_NULL(node->where);
    TEST_ASSERT_EQUAL_STRING("age", node->where->column_name);
    TEST_ASSERT_EQUAL(TOKEN_GT, node->where->operator);

    ast_free((ASTNode*)node);
}

/* ============================================================
 * Test Cases: DropTableNode
 * ============================================================ */

void test_drop_table_node(void) {
    DropTableNode* node = drop_table_node_create("users");
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_DROP_TABLE, node->type);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);

    ast_free((ASTNode*)node);
}

/* ============================================================
 * Test Cases: AST Node Type Name
 * ============================================================ */

void test_ast_node_type_name(void) {
    TEST_ASSERT_EQUAL_STRING("CREATE_TABLE", ast_node_type_name(AST_CREATE_TABLE));
    TEST_ASSERT_EQUAL_STRING("INSERT", ast_node_type_name(AST_INSERT));
    TEST_ASSERT_EQUAL_STRING("SELECT", ast_node_type_name(AST_SELECT));
    TEST_ASSERT_EQUAL_STRING("DROP_TABLE", ast_node_type_name(AST_DROP_TABLE));
}

/* ============================================================
 * Test Cases: Memory Management
 * ============================================================ */

void test_ast_free_null(void) {
    // Should not crash
    ast_free(NULL);
}

void test_complex_ast_tree(void) {
    // Create a complex AST with nested structures
    char** columns = malloc(3 * sizeof(char*));
    columns[0] = strdup("id");
    columns[1] = strdup("name");
    columns[2] = strdup("age");

    Value* val = value_create_integer(25);
    WhereClause* where = where_clause_create("age", TOKEN_GE, val);

    SelectNode* node = select_node_create(columns, 3, "users", where);

    // Verify structure
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(3, node->column_count);
    TEST_ASSERT_NOT_NULL(node->where);

    // Free everything - should not leak
    ast_free((ASTNode*)node);
}

/* ============================================================
 * Main Test Runner
 * ============================================================ */

int main(void) {
    UNITY_BEGIN();

    /* Value Tests */
    RUN_TEST(test_value_create_integer);
    RUN_TEST(test_value_create_text);
    RUN_TEST(test_value_create_korean_text);
    RUN_TEST(test_value_free_null);

    /* ColumnDef Tests */
    RUN_TEST(test_column_def_create_integer);
    RUN_TEST(test_column_def_create_text);
    RUN_TEST(test_column_def_create_korean_name);
    RUN_TEST(test_column_def_free_null);

    /* WhereClause Tests */
    RUN_TEST(test_where_clause_create_equals);
    RUN_TEST(test_where_clause_create_gt);
    RUN_TEST(test_where_clause_free_null);

    /* CreateTableNode Tests */
    RUN_TEST(test_create_table_node_simple);
    RUN_TEST(test_create_table_node_korean_table_name);

    /* InsertNode Tests */
    RUN_TEST(test_insert_node_all_columns);
    RUN_TEST(test_insert_node_specific_columns);

    /* SelectNode Tests */
    RUN_TEST(test_select_node_all_columns);
    RUN_TEST(test_select_node_specific_columns);
    RUN_TEST(test_select_node_with_where);

    /* DropTableNode Tests */
    RUN_TEST(test_drop_table_node);

    /* Utility Tests */
    RUN_TEST(test_ast_node_type_name);

    /* Memory Management Tests */
    RUN_TEST(test_ast_free_null);
    RUN_TEST(test_complex_ast_tree);

    return UNITY_END();
}
