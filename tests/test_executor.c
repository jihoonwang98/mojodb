#define _POSIX_C_SOURCE 200809L
#include "../include/executor.h"
#include "../include/catalog.h"
#include "../include/pager.h"
#include "unity/unity.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* ============================================================
 * Test Setup and Teardown
 * ============================================================ */

static const char* TEST_DB_FILE = "test_executor.db";
static Pager* pager = NULL;
static Catalog* catalog = NULL;
static Executor* executor = NULL;

void setUp(void) {
    // Remove old test database
    unlink(TEST_DB_FILE);

    // Create pager
    Status status = pager_open(TEST_DB_FILE, &pager);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_NOT_NULL(pager);

    // Create catalog
    catalog = catalog_init(pager);
    TEST_ASSERT_NOT_NULL(catalog);

    // Create executor
    executor = executor_init(catalog, pager);
    TEST_ASSERT_NOT_NULL(executor);
}

void tearDown(void) {
    // Free executor
    if (executor) {
        executor_free(executor);
        executor = NULL;
    }

    // Free catalog
    if (catalog) {
        catalog_free(catalog);
        catalog = NULL;
    }

    // Close pager
    if (pager) {
        pager_close(pager);
        pager = NULL;
    }

    // Remove test database
    unlink(TEST_DB_FILE);
}

/* ============================================================
 * Executor Initialization Tests
 * ============================================================ */

void test_executor_init(void) {
    // Already initialized in setUp
    TEST_ASSERT_NOT_NULL(executor);
    TEST_ASSERT_EQUAL(catalog, executor->catalog);
    TEST_ASSERT_EQUAL(pager, executor->pager);
}

void test_executor_free_null(void) {
    // Should not crash
    executor_free(NULL);
}

/* ============================================================
 * ResultSet Tests
 * ============================================================ */

void test_result_set_create(void) {
    const char* columns[] = {"id", "name"};
    ResultSet* rs = result_set_create(columns, 2);

    TEST_ASSERT_NOT_NULL(rs);
    TEST_ASSERT_EQUAL(2, rs->column_count);
    TEST_ASSERT_EQUAL(0, rs->row_count);
    TEST_ASSERT_NOT_NULL(rs->column_names);
    TEST_ASSERT_EQUAL_STRING("id", rs->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("name", rs->column_names[1]);

    result_set_free(rs);
}

void test_result_set_add_row(void) {
    const char* columns[] = {"id", "name"};
    ResultSet* rs = result_set_create(columns, 2);

    // Create a row
    Value row[2];
    row[0].type = TYPE_INTEGER;
    row[0].data.integer_value = 42;
    row[1].type = TYPE_TEXT;
    row[1].data.text_value = strdup("Alice");

    // Add row
    Status status = result_set_add_row(rs, row);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_EQUAL(1, rs->row_count);

    // Verify row data
    TEST_ASSERT_EQUAL(TYPE_INTEGER, rs->rows[0][0]->type);
    TEST_ASSERT_EQUAL(42, rs->rows[0][0]->data.integer_value);
    TEST_ASSERT_EQUAL(TYPE_TEXT, rs->rows[0][1]->type);
    TEST_ASSERT_EQUAL_STRING("Alice", rs->rows[0][1]->data.text_value);

    // Clean up original row
    free(row[1].data.text_value);

    result_set_free(rs);
}

void test_result_set_multiple_rows(void) {
    const char* columns[] = {"id"};
    ResultSet* rs = result_set_create(columns, 1);

    // Add multiple rows
    for (int i = 0; i < 5; i++) {
        Value row[1];
        row[0].type = TYPE_INTEGER;
        row[0].data.integer_value = i;
        result_set_add_row(rs, row);
    }

    TEST_ASSERT_EQUAL(5, rs->row_count);

    // Verify all rows
    for (int i = 0; i < 5; i++) {
        TEST_ASSERT_EQUAL(i, rs->rows[i][0]->data.integer_value);
    }

    result_set_free(rs);
}

void test_result_set_free_null(void) {
    // Should not crash
    result_set_free(NULL);
}

/* ============================================================
 * ExecuteResult Tests
 * ============================================================ */

void test_execute_result_create_success(void) {
    ExecuteResult* result = execute_result_create(
        STATUS_SUCCESS,
        "Query executed successfully",
        NULL,
        0
    );

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL_STRING("Query executed successfully", result->message);
    TEST_ASSERT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(0, result->rows_affected);

    execute_result_free(result);
}

void test_execute_result_create_error(void) {
    ExecuteResult* result = execute_result_create(
        STATUS_ERROR,
        "Table not found",
        NULL,
        0
    );

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);
    TEST_ASSERT_EQUAL_STRING("Table not found", result->message);
    TEST_ASSERT_NULL(result->result_set);

    execute_result_free(result);
}

void test_execute_result_with_result_set(void) {
    // Create result set
    const char* columns[] = {"id", "name"};
    ResultSet* rs = result_set_create(columns, 2);

    Value row[2];
    row[0].type = TYPE_INTEGER;
    row[0].data.integer_value = 1;
    row[1].type = TYPE_TEXT;
    row[1].data.text_value = strdup("Bob");
    result_set_add_row(rs, row);
    free(row[1].data.text_value);

    // Create execute result with result set
    ExecuteResult* result = execute_result_create(
        STATUS_SUCCESS,
        "SELECT completed",
        rs,  // Ownership transferred
        1
    );

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(1, result->result_set->row_count);
    TEST_ASSERT_EQUAL(1, result->rows_affected);

    execute_result_free(result);
}

void test_execute_result_free_null(void) {
    // Should not crash
    execute_result_free(NULL);
}

/* ============================================================
 * Executor Execute Tests (Dispatch)
 * ============================================================ */

void test_executor_execute_null_ast(void) {
    ExecuteResult* result = executor_execute(executor, NULL);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);
    TEST_ASSERT_NOT_NULL(result->message);

    execute_result_free(result);
}

/* ============================================================
 * CREATE TABLE Executor Tests
 * ============================================================ */

void test_execute_create_table_simple(void) {
    // Create AST node
    CreateTableNode node;
    node.type = AST_CREATE_TABLE;
    node.table_name = "users";
    node.column_count = 2;
    node.columns = malloc(2 * sizeof(ColumnDef));

    node.columns[0].column_name = "id";
    node.columns[0].type = TYPE_INTEGER;
    node.columns[0].is_primary_key = true;

    node.columns[1].column_name = "name";
    node.columns[1].type = TYPE_TEXT;
    node.columns[1].is_primary_key = false;

    // Execute
    ExecuteResult* result = executor_execute(executor, (ASTNode*)&node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->message);

    // Verify table was created in catalog
    TableEntry* entry = catalog_find_table(catalog, "users");
    TEST_ASSERT_NOT_NULL(entry);
    TEST_ASSERT_EQUAL_STRING("users", entry->schema->table_name);
    TEST_ASSERT_EQUAL(2, entry->schema->column_count);

    free(node.columns);
    execute_result_free(result);
}

void test_execute_create_table_duplicate(void) {
    // Create first table
    CreateTableNode node1;
    node1.type = AST_CREATE_TABLE;
    node1.table_name = "orders";
    node1.column_count = 1;
    node1.columns = malloc(1 * sizeof(ColumnDef));
    node1.columns[0].column_name = "id";
    node1.columns[0].type = TYPE_INTEGER;
    node1.columns[0].is_primary_key = true;

    ExecuteResult* result1 = executor_execute(executor, (ASTNode*)&node1);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result1->status);
    execute_result_free(result1);

    // Try to create duplicate table
    CreateTableNode node2;
    node2.type = AST_CREATE_TABLE;
    node2.table_name = "orders";
    node2.column_count = 1;
    node2.columns = malloc(1 * sizeof(ColumnDef));
    node2.columns[0].column_name = "id";
    node2.columns[0].type = TYPE_INTEGER;
    node2.columns[0].is_primary_key = true;

    ExecuteResult* result2 = executor_execute(executor, (ASTNode*)&node2);
    TEST_ASSERT_NOT_NULL(result2);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result2->status);
    TEST_ASSERT_NOT_NULL(result2->message);

    free(node1.columns);
    free(node2.columns);
    execute_result_free(result2);
}

void test_execute_create_table_korean(void) {
    // Create table with Korean name
    CreateTableNode node;
    node.type = AST_CREATE_TABLE;
    node.table_name = "사용자";
    node.column_count = 2;
    node.columns = malloc(2 * sizeof(ColumnDef));

    node.columns[0].column_name = "아이디";
    node.columns[0].type = TYPE_INTEGER;
    node.columns[0].is_primary_key = true;

    node.columns[1].column_name = "이름";
    node.columns[1].type = TYPE_TEXT;
    node.columns[1].is_primary_key = false;

    // Execute
    ExecuteResult* result = executor_execute(executor, (ASTNode*)&node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);

    // Verify table was created
    TableEntry* entry = catalog_find_table(catalog, "사용자");
    TEST_ASSERT_NOT_NULL(entry);
    TEST_ASSERT_EQUAL_STRING("사용자", entry->schema->table_name);

    free(node.columns);
    execute_result_free(result);
}

/* ============================================================
 * INSERT Executor Tests
 * ============================================================ */

void test_execute_insert_simple(void) {
    // First create a table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "products";
    create_node.column_count = 2;
    create_node.columns = malloc(2 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "name";
    create_node.columns[1].type = TYPE_TEXT;
    create_node.columns[1].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, create_result->status);
    execute_result_free(create_result);
    free(create_node.columns);

    // Now insert a row
    InsertNode insert_node;
    insert_node.type = AST_INSERT;
    insert_node.table_name = "products";
    insert_node.columns = NULL;
    insert_node.column_count = 0;
    insert_node.value_count = 2;
    insert_node.values = malloc(2 * sizeof(Value*));
    insert_node.values[0] = value_create_integer(1);
    insert_node.values[1] = value_create_text("Laptop");

    ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);

    TEST_ASSERT_NOT_NULL(insert_result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, insert_result->status);
    TEST_ASSERT_EQUAL(1, insert_result->rows_affected);

    value_free(insert_node.values[0]);
    value_free(insert_node.values[1]);
    free(insert_node.values);
    execute_result_free(insert_result);
}

void test_execute_insert_table_not_found(void) {
    // Try to insert into non-existent table
    InsertNode insert_node;
    insert_node.type = AST_INSERT;
    insert_node.table_name = "nonexistent";
    insert_node.columns = NULL;
    insert_node.column_count = 0;
    insert_node.value_count = 1;
    insert_node.values = malloc(1 * sizeof(Value*));
    insert_node.values[0] = value_create_integer(1);

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&insert_node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);

    value_free(insert_node.values[0]);
    free(insert_node.values);
    execute_result_free(result);
}

void test_execute_insert_type_mismatch(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "items";
    create_node.column_count = 1;
    create_node.columns = malloc(1 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // Try to insert TEXT where INTEGER expected
    InsertNode insert_node;
    insert_node.type = AST_INSERT;
    insert_node.table_name = "items";
    insert_node.columns = NULL;
    insert_node.column_count = 0;
    insert_node.value_count = 1;
    insert_node.values = malloc(1 * sizeof(Value*));
    insert_node.values[0] = value_create_text("not an integer");

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&insert_node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);

    value_free(insert_node.values[0]);
    free(insert_node.values);
    execute_result_free(result);
}

void test_execute_insert_duplicate_primary_key(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "customers";
    create_node.column_count = 2;
    create_node.columns = malloc(2 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "name";
    create_node.columns[1].type = TYPE_TEXT;
    create_node.columns[1].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // Insert first row
    InsertNode insert_node1;
    insert_node1.type = AST_INSERT;
    insert_node1.table_name = "customers";
    insert_node1.columns = NULL;
    insert_node1.column_count = 0;
    insert_node1.value_count = 2;
    insert_node1.values = malloc(2 * sizeof(Value*));
    insert_node1.values[0] = value_create_integer(1);
    insert_node1.values[1] = value_create_text("Alice");

    ExecuteResult* result1 = executor_execute(executor, (ASTNode*)&insert_node1);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result1->status);
    execute_result_free(result1);
    value_free(insert_node1.values[0]);
    value_free(insert_node1.values[1]);
    free(insert_node1.values);

    // Try to insert duplicate PRIMARY KEY
    InsertNode insert_node2;
    insert_node2.type = AST_INSERT;
    insert_node2.table_name = "customers";
    insert_node2.columns = NULL;
    insert_node2.column_count = 0;
    insert_node2.value_count = 2;
    insert_node2.values = malloc(2 * sizeof(Value*));
    insert_node2.values[0] = value_create_integer(1);  // Same ID
    insert_node2.values[1] = value_create_text("Bob");

    ExecuteResult* result2 = executor_execute(executor, (ASTNode*)&insert_node2);

    TEST_ASSERT_NOT_NULL(result2);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result2->status);

    value_free(insert_node2.values[0]);
    value_free(insert_node2.values[1]);
    free(insert_node2.values);
    execute_result_free(result2);
}

/* ============================================================
 * SELECT Executor Tests
 * ============================================================ */

void test_execute_select_all_columns(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "employees";
    create_node.column_count = 2;
    create_node.columns = malloc(2 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "name";
    create_node.columns[1].type = TYPE_TEXT;
    create_node.columns[1].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // SELECT * FROM employees
    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;  // SELECT *
    select_node.table_name = "employees";
    select_node.where = NULL;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(2, result->result_set->column_count);
    TEST_ASSERT_EQUAL_STRING("id", result->result_set->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("name", result->result_set->column_names[1]);

    execute_result_free(result);
}

void test_execute_select_specific_columns(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "books";
    create_node.column_count = 3;
    create_node.columns = malloc(3 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "title";
    create_node.columns[1].type = TYPE_TEXT;
    create_node.columns[1].is_primary_key = false;
    create_node.columns[2].column_name = "author";
    create_node.columns[2].type = TYPE_TEXT;
    create_node.columns[2].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // SELECT title FROM books
    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.column_count = 1;
    select_node.columns = malloc(1 * sizeof(char*));
    select_node.columns[0] = "title";
    select_node.table_name = "books";
    select_node.where = NULL;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(1, result->result_set->column_count);
    TEST_ASSERT_EQUAL_STRING("title", result->result_set->column_names[0]);

    free(select_node.columns);
    execute_result_free(result);
}

void test_execute_select_table_not_found(void) {
    // SELECT * FROM nonexistent
    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "nonexistent";
    select_node.where = NULL;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);

    execute_result_free(result);
}

void test_execute_select_invalid_column(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "products2";
    create_node.column_count = 1;
    create_node.columns = malloc(1 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // SELECT invalid_column FROM products2
    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.column_count = 1;
    select_node.columns = malloc(1 * sizeof(char*));
    select_node.columns[0] = "invalid_column";
    select_node.table_name = "products2";
    select_node.where = NULL;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);

    free(select_node.columns);
    execute_result_free(result);
}

/* ============================================================
 * Main Test Runner
 * ============================================================ */

int main(void) {
    UNITY_BEGIN();

    /* Executor Initialization Tests */
    RUN_TEST(test_executor_init);
    RUN_TEST(test_executor_free_null);

    /* ResultSet Tests */
    RUN_TEST(test_result_set_create);
    RUN_TEST(test_result_set_add_row);
    RUN_TEST(test_result_set_multiple_rows);
    RUN_TEST(test_result_set_free_null);

    /* ExecuteResult Tests */
    RUN_TEST(test_execute_result_create_success);
    RUN_TEST(test_execute_result_create_error);
    RUN_TEST(test_execute_result_with_result_set);
    RUN_TEST(test_execute_result_free_null);

    /* Executor Execute Tests */
    RUN_TEST(test_executor_execute_null_ast);

    /* CREATE TABLE Tests */
    RUN_TEST(test_execute_create_table_simple);
    RUN_TEST(test_execute_create_table_duplicate);
    RUN_TEST(test_execute_create_table_korean);

    /* INSERT Tests */
    RUN_TEST(test_execute_insert_simple);
    RUN_TEST(test_execute_insert_table_not_found);
    RUN_TEST(test_execute_insert_type_mismatch);
    RUN_TEST(test_execute_insert_duplicate_primary_key);

    /* SELECT Tests */
    RUN_TEST(test_execute_select_all_columns);
    RUN_TEST(test_execute_select_specific_columns);
    RUN_TEST(test_execute_select_table_not_found);
    RUN_TEST(test_execute_select_invalid_column);

    return UNITY_END();
}
