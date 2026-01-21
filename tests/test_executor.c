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
 * UPDATE Executor Tests
 * ============================================================ */

void test_execute_update_simple(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "inventory";
    create_node.column_count = 3;
    create_node.columns = malloc(3 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "name";
    create_node.columns[1].type = TYPE_TEXT;
    create_node.columns[1].is_primary_key = false;
    create_node.columns[2].column_name = "quantity";
    create_node.columns[2].type = TYPE_INTEGER;
    create_node.columns[2].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, create_result->status);
    execute_result_free(create_result);
    free(create_node.columns);

    // Insert test data
    InsertNode insert_node;
    insert_node.type = AST_INSERT;
    insert_node.table_name = "inventory";
    insert_node.columns = NULL;
    insert_node.column_count = 0;
    insert_node.value_count = 3;
    insert_node.values = malloc(3 * sizeof(Value*));
    insert_node.values[0] = value_create_integer(1);
    insert_node.values[1] = value_create_text("Widget");
    insert_node.values[2] = value_create_integer(10);

    ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, insert_result->status);
    execute_result_free(insert_result);
    value_free(insert_node.values[0]);
    value_free(insert_node.values[1]);
    value_free(insert_node.values[2]);
    free(insert_node.values);

    // UPDATE inventory SET quantity = 20 WHERE id = 1
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "inventory";
    update_node.column_name = "quantity";
    update_node.new_value = value_create_integer(20);
    update_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* update_result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_NOT_NULL(update_result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, update_result->status);
    TEST_ASSERT_EQUAL(1, update_result->rows_affected);

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(update_result);

    // Verify update with SELECT
    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "inventory";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, select_result->status);
    TEST_ASSERT_EQUAL(1, select_result->result_set->row_count);
    TEST_ASSERT_EQUAL(20, select_result->result_set->rows[0][2]->data.integer_value);

    execute_result_free(select_result);
}

void test_execute_update_table_not_found(void) {
    // UPDATE nonexistent SET col = 1
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "nonexistent";
    update_node.column_name = "col";
    update_node.new_value = value_create_integer(1);
    update_node.where = NULL;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);

    value_free(update_node.new_value);
    execute_result_free(result);
}

void test_execute_update_column_not_found(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "settings";
    create_node.column_count = 1;
    create_node.columns = malloc(1 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // UPDATE settings SET invalid_col = 1
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "settings";
    update_node.column_name = "invalid_col";
    update_node.new_value = value_create_integer(1);
    update_node.where = NULL;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);

    value_free(update_node.new_value);
    execute_result_free(result);
}

void test_execute_update_type_mismatch(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "config";
    create_node.column_count = 2;
    create_node.columns = malloc(2 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "count";
    create_node.columns[1].type = TYPE_INTEGER;
    create_node.columns[1].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // UPDATE config SET count = 'text' (type mismatch)
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "config";
    update_node.column_name = "count";
    update_node.new_value = value_create_text("text");
    update_node.where = NULL;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);

    value_free(update_node.new_value);
    execute_result_free(result);
}

/* ============================================================
 * DELETE Executor Tests
 * ============================================================ */

void test_execute_delete_simple(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "logs";
    create_node.column_count = 2;
    create_node.columns = malloc(2 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "message";
    create_node.columns[1].type = TYPE_TEXT;
    create_node.columns[1].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // Insert test data
    InsertNode insert_node1;
    insert_node1.type = AST_INSERT;
    insert_node1.table_name = "logs";
    insert_node1.columns = NULL;
    insert_node1.column_count = 0;
    insert_node1.value_count = 2;
    insert_node1.values = malloc(2 * sizeof(Value*));
    insert_node1.values[0] = value_create_integer(1);
    insert_node1.values[1] = value_create_text("Log entry 1");

    ExecuteResult* insert_result1 = executor_execute(executor, (ASTNode*)&insert_node1);
    execute_result_free(insert_result1);
    value_free(insert_node1.values[0]);
    value_free(insert_node1.values[1]);
    free(insert_node1.values);

    InsertNode insert_node2;
    insert_node2.type = AST_INSERT;
    insert_node2.table_name = "logs";
    insert_node2.columns = NULL;
    insert_node2.column_count = 0;
    insert_node2.value_count = 2;
    insert_node2.values = malloc(2 * sizeof(Value*));
    insert_node2.values[0] = value_create_integer(2);
    insert_node2.values[1] = value_create_text("Log entry 2");

    ExecuteResult* insert_result2 = executor_execute(executor, (ASTNode*)&insert_node2);
    execute_result_free(insert_result2);
    value_free(insert_node2.values[0]);
    value_free(insert_node2.values[1]);
    free(insert_node2.values);

    // DELETE FROM logs WHERE id = 1
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "logs";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* delete_result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_NOT_NULL(delete_result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, delete_result->status);
    TEST_ASSERT_EQUAL(1, delete_result->rows_affected);

    ast_free(delete_node.where);
    execute_result_free(delete_result);

    // Verify deletion with SELECT
    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "logs";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, select_result->status);
    TEST_ASSERT_EQUAL(1, select_result->result_set->row_count);
    TEST_ASSERT_EQUAL(2, select_result->result_set->rows[0][0]->data.integer_value);

    execute_result_free(select_result);
}

void test_execute_delete_table_not_found(void) {
    // DELETE FROM nonexistent
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "nonexistent";
    delete_node.where = NULL;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);

    execute_result_free(result);
}

void test_execute_delete_all_rows(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "temp";
    create_node.column_count = 1;
    create_node.columns = malloc(1 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // Insert multiple rows
    for (int i = 1; i <= 3; i++) {
        InsertNode insert_node;
        insert_node.type = AST_INSERT;
        insert_node.table_name = "temp";
        insert_node.columns = NULL;
        insert_node.column_count = 0;
        insert_node.value_count = 1;
        insert_node.values = malloc(1 * sizeof(Value*));
        insert_node.values[0] = value_create_integer(i);

        ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
        execute_result_free(insert_result);
        value_free(insert_node.values[0]);
        free(insert_node.values);
    }

    // DELETE FROM temp (no WHERE clause)
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "temp";
    delete_node.where = NULL;

    ExecuteResult* delete_result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_NOT_NULL(delete_result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, delete_result->status);
    TEST_ASSERT_EQUAL(3, delete_result->rows_affected);

    execute_result_free(delete_result);

    // Verify all rows deleted
    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "temp";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, select_result->status);
    TEST_ASSERT_EQUAL(0, select_result->result_set->row_count);

    execute_result_free(select_result);
}

/* ============================================================
 * WHERE Clause Evaluator Tests
 * ============================================================ */

/* Helper function to create test table with users */
static void create_users_table_with_data(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "users";
    create_node.column_count = 3;
    create_node.columns = malloc(3 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "name";
    create_node.columns[1].type = TYPE_TEXT;
    create_node.columns[1].is_primary_key = false;
    create_node.columns[2].column_name = "age";
    create_node.columns[2].type = TYPE_INTEGER;
    create_node.columns[2].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // Insert test data: (1, "Alice", 25), (2, "Bob", 30), (3, "Charlie", 20)
    for (int i = 1; i <= 3; i++) {
        InsertNode insert_node;
        insert_node.type = AST_INSERT;
        insert_node.table_name = "users";
        insert_node.columns = NULL;
        insert_node.column_count = 0;
        insert_node.value_count = 3;
        insert_node.values = malloc(3 * sizeof(Value*));
        insert_node.values[0] = value_create_integer(i);

        if (i == 1) {
            insert_node.values[1] = value_create_text("Alice");
            insert_node.values[2] = value_create_integer(25);
        } else if (i == 2) {
            insert_node.values[1] = value_create_text("Bob");
            insert_node.values[2] = value_create_integer(30);
        } else {
            insert_node.values[1] = value_create_text("Charlie");
            insert_node.values[2] = value_create_integer(20);
        }

        ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
        execute_result_free(insert_result);
        value_free(insert_node.values[0]);
        value_free(insert_node.values[1]);
        value_free(insert_node.values[2]);
        free(insert_node.values);
    }
}

/* 1.1 Comparison Operators - INTEGER Tests */

void test_where_equals_integer(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age = 25
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(1, result->result_set->row_count);
    TEST_ASSERT_EQUAL(1, result->result_set->rows[0][0]->data.integer_value);  // id = 1 (Alice)

    ast_free(where);
    execute_result_free(result);
}

void test_where_not_equals_integer(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age != 25
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_NE,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Bob and Charlie

    ast_free(where);
    execute_result_free(result);
}

void test_where_greater_than(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age > 25
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->result_set->row_count);  // Bob (30)
    TEST_ASSERT_EQUAL(2, result->result_set->rows[0][0]->data.integer_value);

    ast_free(where);
    execute_result_free(result);
}

void test_where_less_than(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age < 25
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_LT,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->result_set->row_count);  // Charlie (20)
    TEST_ASSERT_EQUAL(3, result->result_set->rows[0][0]->data.integer_value);

    ast_free(where);
    execute_result_free(result);
}

void test_where_greater_equal(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age >= 25
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GE,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Alice (25) and Bob (30)

    ast_free(where);
    execute_result_free(result);
}

void test_where_less_equal(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age <= 25
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_LE,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Alice (25) and Charlie (20)

    ast_free(where);
    execute_result_free(result);
}

/* 1.2 Comparison Operators - TEXT Tests */

void test_where_equals_text(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE name = 'Alice'
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("Alice"))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->result_set->row_count);
    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[0][1]->data.text_value);

    ast_free(where);
    execute_result_free(result);
}

void test_where_not_equals_text(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE name != 'Alice'
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_NE,
        (ASTNode*)literal_node_create(value_create_text("Alice"))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Bob and Charlie

    ast_free(where);
    execute_result_free(result);
}

void test_where_greater_than_text(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE name > 'Bob' (lexicographic)
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_text("Bob"))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->result_set->row_count);  // Charlie
    TEST_ASSERT_EQUAL_STRING("Charlie", result->result_set->rows[0][1]->data.text_value);

    ast_free(where);
    execute_result_free(result);
}

void test_where_less_than_text(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE name < 'Bob' (lexicographic)
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_LT,
        (ASTNode*)literal_node_create(value_create_text("Bob"))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->result_set->row_count);  // Alice
    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[0][1]->data.text_value);

    ast_free(where);
    execute_result_free(result);
}

void test_where_greater_equal_text(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE name >= 'Bob' (lexicographic)
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_GE,
        (ASTNode*)literal_node_create(value_create_text("Bob"))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Bob and Charlie

    ast_free(where);
    execute_result_free(result);
}

void test_where_less_equal_text(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE name <= 'Bob' (lexicographic)
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_LE,
        (ASTNode*)literal_node_create(value_create_text("Bob"))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Alice and Bob

    ast_free(where);
    execute_result_free(result);
}

/* 1.3 Logical Operators Tests */

void test_where_and_condition(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age >= 25 AND name = 'Alice'
    ASTNode* left_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GE,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* right_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("Alice"))
    );

    ASTNode* where = (ASTNode*)logical_op_node_create(left_cond, TOKEN_AND, right_cond);

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->result_set->row_count);  // Only Alice
    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[0][1]->data.text_value);

    ast_free(where);
    execute_result_free(result);
}

void test_where_or_condition(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age < 25 OR age > 25
    ASTNode* left_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_LT,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* right_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* where = (ASTNode*)logical_op_node_create(left_cond, TOKEN_OR, right_cond);

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Bob (30) and Charlie (20)

    ast_free(where);
    execute_result_free(result);
}

void test_where_korean_그리고(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age >= 25 그리고 name = 'Alice'
    ASTNode* left_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GE,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* right_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("Alice"))
    );

    ASTNode* where = (ASTNode*)logical_op_node_create(left_cond, TOKEN_그리고, right_cond);

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->result_set->row_count);  // Only Alice
    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[0][1]->data.text_value);

    ast_free(where);
    execute_result_free(result);
}

void test_where_korean_또는(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age < 25 또는 age > 25
    ASTNode* left_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_LT,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* right_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* where = (ASTNode*)logical_op_node_create(left_cond, TOKEN_또는, right_cond);

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Bob (30) and Charlie (20)

    ast_free(where);
    execute_result_free(result);
}

/* 1.4 Nested Expressions Tests */

void test_where_and_or_precedence(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE (age = 25 OR age = 30) AND name != 'Charlie'
    ASTNode* age_25 = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* age_30 = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(30))
    );

    ASTNode* age_or = (ASTNode*)logical_op_node_create(age_25, TOKEN_OR, age_30);

    ASTNode* name_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_NE,
        (ASTNode*)literal_node_create(value_create_text("Charlie"))
    );

    ASTNode* where = (ASTNode*)logical_op_node_create(age_or, TOKEN_AND, name_cond);

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Alice and Bob

    ast_free(where);
    execute_result_free(result);
}

void test_where_complex_nested(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE (age < 25 AND name = 'Charlie') OR (age > 25 AND name = 'Bob')
    ASTNode* left_age = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_LT,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* left_name = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("Charlie"))
    );

    ASTNode* left_and = (ASTNode*)logical_op_node_create(left_age, TOKEN_AND, left_name);

    ASTNode* right_age = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* right_name = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("Bob"))
    );

    ASTNode* right_and = (ASTNode*)logical_op_node_create(right_age, TOKEN_AND, right_name);

    ASTNode* where = (ASTNode*)logical_op_node_create(left_and, TOKEN_OR, right_and);

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Charlie and Bob

    ast_free(where);
    execute_result_free(result);
}

void test_where_multiple_ands(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age >= 20 AND age <= 30 AND name != 'Bob'
    ASTNode* cond1 = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GE,
        (ASTNode*)literal_node_create(value_create_integer(20))
    );

    ASTNode* cond2 = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_LE,
        (ASTNode*)literal_node_create(value_create_integer(30))
    );

    ASTNode* and1 = (ASTNode*)logical_op_node_create(cond1, TOKEN_AND, cond2);

    ASTNode* cond3 = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_NE,
        (ASTNode*)literal_node_create(value_create_text("Bob"))
    );

    ASTNode* where = (ASTNode*)logical_op_node_create(and1, TOKEN_AND, cond3);

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Alice and Charlie

    ast_free(where);
    execute_result_free(result);
}

/* 1.5 Error Cases Tests */

void test_where_column_not_found(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE invalid_column = 10
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("invalid_column"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(10))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(0, result->result_set->row_count);  // No matches (column not found = false)

    ast_free(where);
    execute_result_free(result);
}

void test_where_type_mismatch(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age = 'text' (type mismatch)
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("text"))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(0, result->result_set->row_count);  // No matches (type mismatch = false)

    ast_free(where);
    execute_result_free(result);
}

void test_where_null_where_clause(void) {
    create_users_table_with_data();

    // SELECT * FROM users (no WHERE clause)
    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(3, result->result_set->row_count);  // All rows match

    execute_result_free(result);
}

/* 1.6 Integration Tests */

void test_select_with_where_filter(void) {
    create_users_table_with_data();

    // SELECT name FROM users WHERE age > 20
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(20))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.column_count = 1;
    select_node.columns = malloc(1 * sizeof(char*));
    select_node.columns[0] = "name";
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);
    TEST_ASSERT_EQUAL(1, result->result_set->column_count);
    TEST_ASSERT_EQUAL_STRING("name", result->result_set->column_names[0]);

    ast_free(where);
    free(select_node.columns);
    execute_result_free(result);
}

void test_update_with_complex_where(void) {
    create_users_table_with_data();

    // UPDATE users SET age = 35 WHERE age >= 25 AND name = 'Bob'
    ASTNode* age_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GE,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* name_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("Bob"))
    );

    ASTNode* where = (ASTNode*)logical_op_node_create(age_cond, TOKEN_AND, name_cond);

    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "users";
    update_node.column_name = "age";
    update_node.new_value = value_create_integer(35);
    update_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->rows_affected);  // Only Bob updated

    value_free(update_node.new_value);
    ast_free(where);
    execute_result_free(result);

    // Verify with SELECT
    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("Bob"))
    );

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(35, select_result->result_set->rows[0][2]->data.integer_value);

    ast_free(select_node.where);
    execute_result_free(select_result);
}

void test_delete_with_complex_where(void) {
    create_users_table_with_data();

    // DELETE FROM users WHERE age < 25 OR age > 25
    ASTNode* left_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_LT,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* right_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ASTNode* where = (ASTNode*)logical_op_node_create(left_cond, TOKEN_OR, right_cond);

    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "users";
    delete_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->rows_affected);  // Bob and Charlie deleted

    ast_free(where);
    execute_result_free(result);

    // Verify with SELECT
    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(1, select_result->result_set->row_count);  // Only Alice remains
    TEST_ASSERT_EQUAL_STRING("Alice", select_result->result_set->rows[0][1]->data.text_value);

    execute_result_free(select_result);
}

/* ============================================================
 * Additional Edge Case Tests (P3.6/P3.8 Coverage)
 * ============================================================ */

void test_select_where_valid_but_no_match(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age = 999 (valid WHERE, but no rows match)
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(999))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(0, result->result_set->row_count);  // Empty result

    ast_free(where);
    execute_result_free(result);
}

void test_select_where_text_with_quotes(void) {
    // Create table with text column
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "quotes_test";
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

    // Insert row with simple text
    InsertNode insert_node;
    insert_node.type = AST_INSERT;
    insert_node.table_name = "quotes_test";
    insert_node.columns = NULL;
    insert_node.column_count = 0;
    insert_node.value_count = 2;
    insert_node.values = malloc(2 * sizeof(Value*));
    insert_node.values[0] = value_create_integer(1);
    insert_node.values[1] = value_create_text("O'Brien");  // Text with quote

    ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, insert_result->status);
    execute_result_free(insert_result);
    value_free(insert_node.values[0]);
    value_free(insert_node.values[1]);
    free(insert_node.values);

    // SELECT * FROM quotes_test WHERE name = "O'Brien"
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("O'Brien"))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "quotes_test";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->result_set->row_count);
    TEST_ASSERT_EQUAL_STRING("O'Brien", result->result_set->rows[0][1]->data.text_value);

    ast_free(where);
    execute_result_free(result);
}

void test_select_where_all_rows_match(void) {
    create_users_table_with_data();

    // SELECT * FROM users WHERE age > 0 (all rows match)
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(0))
    );

    SelectNode select_node;
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&select_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(3, result->result_set->row_count);  // All 3 users match

    ast_free(where);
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

    /* UPDATE Tests */
    RUN_TEST(test_execute_update_simple);
    RUN_TEST(test_execute_update_table_not_found);
    RUN_TEST(test_execute_update_column_not_found);
    RUN_TEST(test_execute_update_type_mismatch);

    /* DELETE Tests */
    RUN_TEST(test_execute_delete_simple);
    RUN_TEST(test_execute_delete_table_not_found);
    RUN_TEST(test_execute_delete_all_rows);

    /* WHERE Clause Evaluator Tests - Comparison Operators (INTEGER) */
    RUN_TEST(test_where_equals_integer);
    RUN_TEST(test_where_not_equals_integer);
    RUN_TEST(test_where_greater_than);
    RUN_TEST(test_where_less_than);
    RUN_TEST(test_where_greater_equal);
    RUN_TEST(test_where_less_equal);

    /* WHERE Clause Evaluator Tests - Comparison Operators (TEXT) */
    RUN_TEST(test_where_equals_text);
    RUN_TEST(test_where_not_equals_text);
    RUN_TEST(test_where_greater_than_text);
    RUN_TEST(test_where_less_than_text);
    RUN_TEST(test_where_greater_equal_text);
    RUN_TEST(test_where_less_equal_text);

    /* WHERE Clause Evaluator Tests - Logical Operators */
    RUN_TEST(test_where_and_condition);
    RUN_TEST(test_where_or_condition);
    RUN_TEST(test_where_korean_그리고);
    RUN_TEST(test_where_korean_또는);

    /* WHERE Clause Evaluator Tests - Nested Expressions */
    RUN_TEST(test_where_and_or_precedence);
    RUN_TEST(test_where_complex_nested);
    RUN_TEST(test_where_multiple_ands);

    /* WHERE Clause Evaluator Tests - Error Cases */
    RUN_TEST(test_where_column_not_found);
    RUN_TEST(test_where_type_mismatch);
    RUN_TEST(test_where_null_where_clause);

    /* WHERE Clause Evaluator Tests - Integration */
    RUN_TEST(test_select_with_where_filter);
    RUN_TEST(test_update_with_complex_where);
    RUN_TEST(test_delete_with_complex_where);

    /* WHERE Clause Evaluator Tests - Additional Edge Cases (P3.6/P3.8) */
    RUN_TEST(test_select_where_valid_but_no_match);
    RUN_TEST(test_select_where_text_with_quotes);
    RUN_TEST(test_select_where_all_rows_match);

    return UNITY_END();
}
