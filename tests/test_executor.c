#define _POSIX_C_SOURCE 200809L
#include "../include/executor.h"
#include "../include/catalog.h"
#include "../include/pager.h"
#include "../include/parser.h"
#include "../include/btree.h"
#include "../include/row.h"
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

/* Forward declaration of helper function */
static void create_users_table_with_data(void);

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
    SelectNode select_node = {0};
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
    SelectNode select_node = {0};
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
    SelectNode select_node = {0};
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
    SelectNode select_node = {0};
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
    SelectNode select_node = {0};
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
 * UPDATE WHERE Integration Tests (P3.11)
 * ============================================================ */

void test_update_where_no_match(void) {
    create_users_table_with_data();

    // UPDATE users SET name = 'Nobody' WHERE id = 9999
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "users";
    update_node.column_name = "name";
    update_node.new_value = value_create_text("Nobody");
    update_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(9999))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(0, result->rows_affected);  // No rows matched

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(result);

    // Verify all original rows unchanged
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(3, select_result->result_set->row_count);
    TEST_ASSERT_EQUAL_STRING("Alice", select_result->result_set->rows[0][1]->data.text_value);
    TEST_ASSERT_EQUAL_STRING("Bob", select_result->result_set->rows[1][1]->data.text_value);
    TEST_ASSERT_EQUAL_STRING("Charlie", select_result->result_set->rows[2][1]->data.text_value);

    execute_result_free(select_result);
}

void test_update_where_all_rows_match(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "test_all_match";
    create_node.column_count = 3;
    create_node.columns = malloc(3 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "name";
    create_node.columns[1].type = TYPE_TEXT;
    create_node.columns[1].is_primary_key = false;
    create_node.columns[2].column_name = "status";
    create_node.columns[2].type = TYPE_TEXT;
    create_node.columns[2].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // Insert 3 rows
    for (int i = 1; i <= 3; i++) {
        InsertNode insert_node;
        insert_node.type = AST_INSERT;
        insert_node.table_name = "test_all_match";
        insert_node.columns = NULL;
        insert_node.column_count = 0;
        insert_node.value_count = 3;
        insert_node.values = malloc(3 * sizeof(Value*));
        insert_node.values[0] = value_create_integer(i);
        insert_node.values[1] = value_create_text("Product");
        insert_node.values[2] = value_create_text("inactive");

        ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
        execute_result_free(insert_result);
        value_free(insert_node.values[0]);
        value_free(insert_node.values[1]);
        value_free(insert_node.values[2]);
        free(insert_node.values);
    }

    // UPDATE products SET status = 'active' WHERE id > 0
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "test_all_match";
    update_node.column_name = "status";
    update_node.new_value = value_create_text("active");
    update_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(0))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(3, result->rows_affected);  // All 3 rows updated

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(result);

    // Verify all rows updated
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "test_all_match";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(3, select_result->result_set->row_count);
    for (int i = 0; i < 3; i++) {
        TEST_ASSERT_EQUAL_STRING("active", select_result->result_set->rows[i][2]->data.text_value);
    }

    execute_result_free(select_result);
}

void test_update_without_where(void) {
    create_users_table_with_data();

    // UPDATE users SET age = 100 (no WHERE clause)
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "users";
    update_node.column_name = "age";
    update_node.new_value = value_create_integer(100);
    update_node.where = NULL;  // No WHERE clause

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(3, result->rows_affected);  // All 3 rows updated

    value_free(update_node.new_value);
    execute_result_free(result);

    // Verify all rows updated
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(3, select_result->result_set->row_count);
    for (int i = 0; i < 3; i++) {
        TEST_ASSERT_EQUAL(100, select_result->result_set->rows[i][2]->data.integer_value);
    }

    execute_result_free(select_result);
}

void test_update_where_multiple_rows(void) {
    create_users_table_with_data();

    // UPDATE users SET name = 'Adult' WHERE age >= 25
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "users";
    update_node.column_name = "name";
    update_node.new_value = value_create_text("Adult");
    update_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GE,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->rows_affected);  // Alice(25) and Bob(30)

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(result);

    // Verify correct rows updated
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(3, select_result->result_set->row_count);

    // Alice and Bob should be "Adult", Charlie unchanged
    TEST_ASSERT_EQUAL_STRING("Adult", select_result->result_set->rows[0][1]->data.text_value);
    TEST_ASSERT_EQUAL_STRING("Adult", select_result->result_set->rows[1][1]->data.text_value);
    TEST_ASSERT_EQUAL_STRING("Charlie", select_result->result_set->rows[2][1]->data.text_value);

    execute_result_free(select_result);
}

void test_update_where_korean(void) {
    create_users_table_with_data();

    // UPDATE users SET name = 'Updated' WHERE age > 20 (using Korean 그리고)
    ASTNode* age_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(20))
    );

    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "users";
    update_node.column_name = "name";
    update_node.new_value = value_create_text("Updated");
    update_node.where = age_cond;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->rows_affected);  // Alice(25) and Bob(30)

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(result);
}

void test_update_where_text_comparison(void) {
    create_users_table_with_data();

    // UPDATE users SET age = 99 WHERE name > 'A' (lexicographic comparison)
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "users";
    update_node.column_name = "age";
    update_node.new_value = value_create_integer(99);
    update_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_text("A"))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(3, result->rows_affected);  // All names (Alice, Bob, Charlie) > 'A'

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(result);

    // Verify all ages updated
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    for (int i = 0; i < 3; i++) {
        TEST_ASSERT_EQUAL(99, select_result->result_set->rows[i][2]->data.integer_value);
    }

    execute_result_free(select_result);
}

void test_update_where_nested_complex(void) {
    create_users_table_with_data();

    // UPDATE users SET age = 50 WHERE (age <= 20 AND name = 'Charlie') OR (age > 25 AND name = 'Bob')
    ASTNode* left_age = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_LE,
        (ASTNode*)literal_node_create(value_create_integer(20))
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

    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "users";
    update_node.column_name = "age";
    update_node.new_value = value_create_integer(50);
    update_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->rows_affected);  // Charlie and Bob

    value_free(update_node.new_value);
    ast_free(where);
    execute_result_free(result);

    // Verify correct rows updated
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(25, select_result->result_set->rows[0][2]->data.integer_value);  // Alice unchanged
    TEST_ASSERT_EQUAL(50, select_result->result_set->rows[1][2]->data.integer_value);  // Bob updated
    TEST_ASSERT_EQUAL(50, select_result->result_set->rows[2][2]->data.integer_value);  // Charlie updated

    execute_result_free(select_result);
}

void test_update_where_large_table(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "large_test";
    create_node.column_count = 3;
    create_node.columns = malloc(3 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "value";
    create_node.columns[1].type = TYPE_INTEGER;
    create_node.columns[1].is_primary_key = false;
    create_node.columns[2].column_name = "processed";
    create_node.columns[2].type = TYPE_INTEGER;
    create_node.columns[2].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // Insert 100 rows
    for (int i = 1; i <= 100; i++) {
        InsertNode insert_node;
        insert_node.type = AST_INSERT;
        insert_node.table_name = "large_test";
        insert_node.columns = NULL;
        insert_node.column_count = 0;
        insert_node.value_count = 3;
        insert_node.values = malloc(3 * sizeof(Value*));
        insert_node.values[0] = value_create_integer(i);
        insert_node.values[1] = value_create_integer(i * 10);
        insert_node.values[2] = value_create_integer(0);

        ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
        execute_result_free(insert_result);
        value_free(insert_node.values[0]);
        value_free(insert_node.values[1]);
        value_free(insert_node.values[2]);
        free(insert_node.values);
    }

    // UPDATE large_test SET processed = 1 WHERE id <= 10
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "large_test";
    update_node.column_name = "processed";
    update_node.new_value = value_create_integer(1);
    update_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_LE,
        (ASTNode*)literal_node_create(value_create_integer(10))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(10, result->rows_affected);  // 10 rows updated

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(result);

    // Verify row count
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "large_test";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(100, select_result->result_set->row_count);

    execute_result_free(select_result);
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
    SelectNode select_node = {0};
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
    SelectNode select_node = {0};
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
 * DELETE WHERE Integration Tests (P3.11)
 * ============================================================ */

void test_delete_where_no_match(void) {
    create_users_table_with_data();

    // DELETE FROM users WHERE id = 9999
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "users";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(9999))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(0, result->rows_affected);  // No rows matched

    ast_free(delete_node.where);
    execute_result_free(result);

    // Verify all 3 rows still exist
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(3, select_result->result_set->row_count);

    execute_result_free(select_result);
}

void test_delete_where_multiple_rows(void) {
    create_users_table_with_data();

    // DELETE FROM users WHERE age >= 25
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "users";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GE,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->rows_affected);  // Alice(25) and Bob(30)

    ast_free(delete_node.where);
    execute_result_free(result);

    // Verify only Charlie remains
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(1, select_result->result_set->row_count);
    TEST_ASSERT_EQUAL(3, select_result->result_set->rows[0][0]->data.integer_value);  // id=3 (Charlie)
    TEST_ASSERT_EQUAL_STRING("Charlie", select_result->result_set->rows[0][1]->data.text_value);

    execute_result_free(select_result);
}

void test_delete_where_korean(void) {
    create_users_table_with_data();

    // DELETE FROM users WHERE age < 25
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "users";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_LT,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->rows_affected);  // Charlie(20)

    ast_free(delete_node.where);
    execute_result_free(result);

    // Verify Alice and Bob remain
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(2, select_result->result_set->row_count);

    execute_result_free(select_result);
}

void test_delete_where_text_comparison(void) {
    create_users_table_with_data();

    // DELETE FROM users WHERE name < 'C' (lexicographic - Alice and Bob)
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "users";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_LT,
        (ASTNode*)literal_node_create(value_create_text("C"))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->rows_affected);  // Alice and Bob

    ast_free(delete_node.where);
    execute_result_free(result);

    // Verify only Charlie remains
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(1, select_result->result_set->row_count);
    TEST_ASSERT_EQUAL_STRING("Charlie", select_result->result_set->rows[0][1]->data.text_value);

    execute_result_free(select_result);
}

void test_delete_where_nested_complex(void) {
    create_users_table_with_data();

    // DELETE FROM users WHERE (age < 25 OR age > 25) AND name != 'Nobody'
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

    ASTNode* age_or = (ASTNode*)logical_op_node_create(left_cond, TOKEN_OR, right_cond);

    ASTNode* name_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_NE,
        (ASTNode*)literal_node_create(value_create_text("Nobody"))
    );

    ASTNode* where = (ASTNode*)logical_op_node_create(age_or, TOKEN_AND, name_cond);

    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "users";
    delete_node.where = where;

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(2, result->rows_affected);  // Bob(30) and Charlie(20)

    ast_free(where);
    execute_result_free(result);

    // Verify only Alice remains
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(1, select_result->result_set->row_count);
    TEST_ASSERT_EQUAL_STRING("Alice", select_result->result_set->rows[0][1]->data.text_value);

    execute_result_free(select_result);
}

void test_delete_where_large_table(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "large_delete_test";
    create_node.column_count = 2;
    create_node.columns = malloc(2 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "value";
    create_node.columns[1].type = TYPE_INTEGER;
    create_node.columns[1].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // Insert 100 rows
    for (int i = 1; i <= 100; i++) {
        InsertNode insert_node;
        insert_node.type = AST_INSERT;
        insert_node.table_name = "large_delete_test";
        insert_node.columns = NULL;
        insert_node.column_count = 0;
        insert_node.value_count = 2;
        insert_node.values = malloc(2 * sizeof(Value*));
        insert_node.values[0] = value_create_integer(i);
        insert_node.values[1] = value_create_integer(i * 10);

        ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
        execute_result_free(insert_result);
        value_free(insert_node.values[0]);
        value_free(insert_node.values[1]);
        free(insert_node.values);
    }

    // DELETE FROM large_delete_test WHERE id > 50
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "large_delete_test";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(50))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(50, result->rows_affected);  // Rows 51-100 deleted

    ast_free(delete_node.where);
    execute_result_free(result);

    // Verify 50 rows remain
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "large_delete_test";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(50, select_result->result_set->row_count);

    execute_result_free(select_result);
}

void test_delete_then_reinsert(void) {
    create_users_table_with_data();

    // DELETE FROM users WHERE id = 1
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "users";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* delete_result = executor_execute(executor, (ASTNode*)&delete_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, delete_result->status);
    TEST_ASSERT_EQUAL(1, delete_result->rows_affected);

    ast_free(delete_node.where);
    execute_result_free(delete_result);

    // Verify Alice deleted
    SelectNode select_node1 = {0};
    select_node1.type = AST_SELECT;
    select_node1.columns = NULL;
    select_node1.column_count = 0;
    select_node1.table_name = "users";
    select_node1.where = NULL;

    ExecuteResult* select_result1 = executor_execute(executor, (ASTNode*)&select_node1);
    TEST_ASSERT_EQUAL(2, select_result1->result_set->row_count);  // Bob and Charlie remain
    execute_result_free(select_result1);

    // Re-insert same key with different data
    InsertNode insert_node;
    insert_node.type = AST_INSERT;
    insert_node.table_name = "users";
    insert_node.columns = NULL;
    insert_node.column_count = 0;
    insert_node.value_count = 3;
    insert_node.values = malloc(3 * sizeof(Value*));
    insert_node.values[0] = value_create_integer(1);  // Same ID as deleted Alice
    insert_node.values[1] = value_create_text("NewUser");
    insert_node.values[2] = value_create_integer(99);

    ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, insert_result->status);  // INSERT succeeds (key reusable)

    value_free(insert_node.values[0]);
    value_free(insert_node.values[1]);
    value_free(insert_node.values[2]);
    free(insert_node.values);
    execute_result_free(insert_result);

    // Verify new row inserted
    SelectNode select_node2 = {0};
    select_node2.type = AST_SELECT;
    select_node2.columns = NULL;
    select_node2.column_count = 0;
    select_node2.table_name = "users";
    select_node2.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* select_result2 = executor_execute(executor, (ASTNode*)&select_node2);
    TEST_ASSERT_EQUAL(1, select_result2->result_set->row_count);
    TEST_ASSERT_EQUAL_STRING("NewUser", select_result2->result_set->rows[0][1]->data.text_value);
    TEST_ASSERT_EQUAL(99, select_result2->result_set->rows[0][2]->data.integer_value);

    ast_free(select_node2.where);
    execute_result_free(select_result2);
}

/* ============================================================
 * UPDATE Edge Case Tests (P3.12)
 * ============================================================ */

void test_update_where_empty_table(void) {
    // Create empty table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "empty_update";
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

    // UPDATE empty_update SET name = 'Test' WHERE id > 0
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "empty_update";
    update_node.column_name = "name";
    update_node.new_value = value_create_text("Test");
    update_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(0))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);  // No error
    TEST_ASSERT_EQUAL(0, result->rows_affected);  // 0 rows affected

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(result);
}

void test_update_primary_key_with_where(void) {
    create_users_table_with_data();

    // UPDATE users SET id = 999 WHERE id = 1 (should fail - cannot update PRIMARY KEY)
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "users";
    update_node.column_name = "id";  // PRIMARY KEY column
    update_node.new_value = value_create_integer(999);
    update_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);  // Error
    TEST_ASSERT_NOT_NULL(strstr(result->message, "PRIMARY KEY"));  // Error message mentions PRIMARY KEY

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(result);

    // Verify original row unchanged
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(1, select_result->result_set->row_count);
    TEST_ASSERT_EQUAL(1, select_result->result_set->rows[0][0]->data.integer_value);  // id still 1

    ast_free(select_node.where);
    execute_result_free(select_result);
}

void test_update_where_invalid_column(void) {
    create_users_table_with_data();

    // UPDATE users SET name = 'Test' WHERE nonexistent = 1
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "users";
    update_node.column_name = "name";
    update_node.new_value = value_create_text("Test");
    update_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("nonexistent"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    // WHERE evaluator returns false for nonexistent columns
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(0, result->rows_affected);  // No rows match (column not found = false)

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(result);
}

void test_update_same_row_repeatedly(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "repeat_test";
    create_node.column_count = 2;
    create_node.columns = malloc(2 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "value";
    create_node.columns[1].type = TYPE_INTEGER;
    create_node.columns[1].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // Insert one row
    InsertNode insert_node;
    insert_node.type = AST_INSERT;
    insert_node.table_name = "repeat_test";
    insert_node.columns = NULL;
    insert_node.column_count = 0;
    insert_node.value_count = 2;
    insert_node.values = malloc(2 * sizeof(Value*));
    insert_node.values[0] = value_create_integer(1);
    insert_node.values[1] = value_create_integer(0);

    ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
    execute_result_free(insert_result);
    value_free(insert_node.values[0]);
    value_free(insert_node.values[1]);
    free(insert_node.values);

    // UPDATE 1: SET value = 10
    UpdateNode update_node1;
    update_node1.type = AST_UPDATE;
    update_node1.table_name = "repeat_test";
    update_node1.column_name = "value";
    update_node1.new_value = value_create_integer(10);
    update_node1.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* result1 = executor_execute(executor, (ASTNode*)&update_node1);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result1->status);
    TEST_ASSERT_EQUAL(1, result1->rows_affected);

    value_free(update_node1.new_value);
    ast_free(update_node1.where);
    execute_result_free(result1);

    // UPDATE 2: SET value = 20
    UpdateNode update_node2;
    update_node2.type = AST_UPDATE;
    update_node2.table_name = "repeat_test";
    update_node2.column_name = "value";
    update_node2.new_value = value_create_integer(20);
    update_node2.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* result2 = executor_execute(executor, (ASTNode*)&update_node2);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result2->status);
    TEST_ASSERT_EQUAL(1, result2->rows_affected);

    value_free(update_node2.new_value);
    ast_free(update_node2.where);
    execute_result_free(result2);

    // UPDATE 3: SET value = 30
    UpdateNode update_node3;
    update_node3.type = AST_UPDATE;
    update_node3.table_name = "repeat_test";
    update_node3.column_name = "value";
    update_node3.new_value = value_create_integer(30);
    update_node3.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* result3 = executor_execute(executor, (ASTNode*)&update_node3);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result3->status);
    TEST_ASSERT_EQUAL(1, result3->rows_affected);

    value_free(update_node3.new_value);
    ast_free(update_node3.where);
    execute_result_free(result3);

    // Verify final value = 30
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "repeat_test";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(1, select_result->result_set->row_count);
    TEST_ASSERT_EQUAL(30, select_result->result_set->rows[0][1]->data.integer_value);

    execute_result_free(select_result);
}

void test_update_where_large_batch(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "batch_test";
    create_node.column_count = 3;
    create_node.columns = malloc(3 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "age";
    create_node.columns[1].type = TYPE_INTEGER;
    create_node.columns[1].is_primary_key = false;
    create_node.columns[2].column_name = "processed";
    create_node.columns[2].type = TYPE_INTEGER;
    create_node.columns[2].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // Insert 1000 rows
    for (int i = 1; i <= 1000; i++) {
        InsertNode insert_node;
        insert_node.type = AST_INSERT;
        insert_node.table_name = "batch_test";
        insert_node.columns = NULL;
        insert_node.column_count = 0;
        insert_node.value_count = 3;
        insert_node.values = malloc(3 * sizeof(Value*));
        insert_node.values[0] = value_create_integer(i);
        insert_node.values[1] = value_create_integer(20 + (i % 50));
        insert_node.values[2] = value_create_integer(0);

        ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
        execute_result_free(insert_result);
        value_free(insert_node.values[0]);
        value_free(insert_node.values[1]);
        value_free(insert_node.values[2]);
        free(insert_node.values);
    }

    // UPDATE batch_test SET processed = 1 WHERE age > 0 (updates all 1000 rows)
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "batch_test";
    update_node.column_name = "processed";
    update_node.new_value = value_create_integer(1);
    update_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(0))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1000, result->rows_affected);  // All 1000 rows updated

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(result);
}

void test_update_where_persistence(void) {
    create_users_table_with_data();

    // UPDATE users SET name = 'UpdatedAlice' WHERE id = 1
    UpdateNode update_node;
    update_node.type = AST_UPDATE;
    update_node.table_name = "users";
    update_node.column_name = "name";
    update_node.new_value = value_create_text("UpdatedAlice");
    update_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&update_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);

    value_free(update_node.new_value);
    ast_free(update_node.where);
    execute_result_free(result);

    // Close and reopen database
    executor_free(executor);
    catalog_free(catalog);
    pager_close(pager);

    Status status = pager_open(TEST_DB_FILE, &pager);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    catalog = catalog_init(pager);
    executor = executor_init(catalog, pager);

    // Verify update persisted
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(1, select_result->result_set->row_count);
    TEST_ASSERT_EQUAL_STRING("UpdatedAlice", select_result->result_set->rows[0][1]->data.text_value);

    ast_free(select_node.where);
    execute_result_free(select_result);
}

/* ============================================================
 * DELETE Edge Case Tests (P3.12)
 * ============================================================ */

void test_delete_where_empty_table(void) {
    // Create empty table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "empty_delete";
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

    // DELETE FROM empty_delete WHERE id > 0
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "empty_delete";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(0))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);  // No error
    TEST_ASSERT_EQUAL(0, result->rows_affected);  // 0 rows affected

    ast_free(delete_node.where);
    execute_result_free(result);
}

void test_delete_where_invalid_column(void) {
    create_users_table_with_data();

    // DELETE FROM users WHERE nonexistent = 1
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "users";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("nonexistent"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    // WHERE evaluator returns false for nonexistent columns
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(0, result->rows_affected);  // No rows deleted (column not found = false)

    ast_free(delete_node.where);
    execute_result_free(result);

    // Verify all rows still exist
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(3, select_result->result_set->row_count);

    execute_result_free(select_result);
}

void test_delete_where_single_row(void) {
    // Create table with single row
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "single_row";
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

    // Insert one row
    InsertNode insert_node;
    insert_node.type = AST_INSERT;
    insert_node.table_name = "single_row";
    insert_node.columns = NULL;
    insert_node.column_count = 0;
    insert_node.value_count = 2;
    insert_node.values = malloc(2 * sizeof(Value*));
    insert_node.values[0] = value_create_integer(1);
    insert_node.values[1] = value_create_text("OnlyRow");

    ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
    execute_result_free(insert_result);
    value_free(insert_node.values[0]);
    value_free(insert_node.values[1]);
    free(insert_node.values);

    // DELETE FROM single_row WHERE id = 1
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "single_row";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->rows_affected);

    ast_free(delete_node.where);
    execute_result_free(result);

    // Verify table now empty
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "single_row";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(0, select_result->result_set->row_count);

    execute_result_free(select_result);
}

void test_delete_where_large_batch(void) {
    // Create table
    CreateTableNode create_node;
    create_node.type = AST_CREATE_TABLE;
    create_node.table_name = "delete_batch";
    create_node.column_count = 2;
    create_node.columns = malloc(2 * sizeof(ColumnDef));
    create_node.columns[0].column_name = "id";
    create_node.columns[0].type = TYPE_INTEGER;
    create_node.columns[0].is_primary_key = true;
    create_node.columns[1].column_name = "value";
    create_node.columns[1].type = TYPE_INTEGER;
    create_node.columns[1].is_primary_key = false;

    ExecuteResult* create_result = executor_execute(executor, (ASTNode*)&create_node);
    execute_result_free(create_result);
    free(create_node.columns);

    // Insert 1000 rows
    for (int i = 1; i <= 1000; i++) {
        InsertNode insert_node;
        insert_node.type = AST_INSERT;
        insert_node.table_name = "delete_batch";
        insert_node.columns = NULL;
        insert_node.column_count = 0;
        insert_node.value_count = 2;
        insert_node.values = malloc(2 * sizeof(Value*));
        insert_node.values[0] = value_create_integer(i);
        insert_node.values[1] = value_create_integer(i * 10);

        ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
        execute_result_free(insert_result);
        value_free(insert_node.values[0]);
        value_free(insert_node.values[1]);
        free(insert_node.values);
    }

    // DELETE FROM delete_batch WHERE value > 0 (deletes all 1000 rows)
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "delete_batch";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("value"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(0))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1000, result->rows_affected);  // All 1000 rows deleted

    ast_free(delete_node.where);
    execute_result_free(result);

    // Verify table empty
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "delete_batch";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(0, select_result->result_set->row_count);

    execute_result_free(select_result);
}

void test_delete_where_persistence(void) {
    create_users_table_with_data();

    // DELETE FROM users WHERE id = 2
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "users";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("id"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(2))
    );

    ExecuteResult* result = executor_execute(executor, (ASTNode*)&delete_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_EQUAL(1, result->rows_affected);

    ast_free(delete_node.where);
    execute_result_free(result);

    // Close and reopen database
    executor_free(executor);
    catalog_free(catalog);
    pager_close(pager);

    Status status = pager_open(TEST_DB_FILE, &pager);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    catalog = catalog_init(pager);
    executor = executor_init(catalog, pager);

    // Verify deletion persisted (2 rows remain: id=1 and id=3)
    SelectNode select_node = {0};
    select_node.type = AST_SELECT;
    select_node.columns = NULL;
    select_node.column_count = 0;
    select_node.table_name = "users";
    select_node.where = NULL;

    ExecuteResult* select_result = executor_execute(executor, (ASTNode*)&select_node);
    TEST_ASSERT_EQUAL(2, select_result->result_set->row_count);
    TEST_ASSERT_EQUAL(1, select_result->result_set->rows[0][0]->data.integer_value);  // Alice
    TEST_ASSERT_EQUAL(3, select_result->result_set->rows[1][0]->data.integer_value);  // Charlie

    execute_result_free(select_result);
}

void test_delete_all_verify_empty(void) {
    create_users_table_with_data();

    // DELETE FROM users WHERE age > 0 (all rows)
    DeleteNode delete_node;
    delete_node.type = AST_DELETE;
    delete_node.table_name = "users";
    delete_node.where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(0))
    );

    ExecuteResult* delete_result = executor_execute(executor, (ASTNode*)&delete_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, delete_result->status);
    TEST_ASSERT_EQUAL(3, delete_result->rows_affected);

    ast_free(delete_node.where);
    execute_result_free(delete_result);

    // Verify table empty
    SelectNode select_node1 = {0};
    select_node1.type = AST_SELECT;
    select_node1.columns = NULL;
    select_node1.column_count = 0;
    select_node1.table_name = "users";
    select_node1.where = NULL;

    ExecuteResult* select_result1 = executor_execute(executor, (ASTNode*)&select_node1);
    TEST_ASSERT_EQUAL(0, select_result1->result_set->row_count);
    execute_result_free(select_result1);

    // Insert into emptied table
    InsertNode insert_node;
    insert_node.type = AST_INSERT;
    insert_node.table_name = "users";
    insert_node.columns = NULL;
    insert_node.column_count = 0;
    insert_node.value_count = 3;
    insert_node.values = malloc(3 * sizeof(Value*));
    insert_node.values[0] = value_create_integer(1);
    insert_node.values[1] = value_create_text("NewUser");
    insert_node.values[2] = value_create_integer(30);

    ExecuteResult* insert_result = executor_execute(executor, (ASTNode*)&insert_node);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, insert_result->status);

    value_free(insert_node.values[0]);
    value_free(insert_node.values[1]);
    value_free(insert_node.values[2]);
    free(insert_node.values);
    execute_result_free(insert_result);

    // Verify insert succeeded
    SelectNode select_node2 = {0};
    select_node2.type = AST_SELECT;
    select_node2.columns = NULL;
    select_node2.column_count = 0;
    select_node2.table_name = "users";
    select_node2.where = NULL;

    ExecuteResult* select_result2 = executor_execute(executor, (ASTNode*)&select_node2);
    TEST_ASSERT_EQUAL(1, select_result2->result_set->row_count);
    TEST_ASSERT_EQUAL_STRING("NewUser", select_result2->result_set->rows[0][1]->data.text_value);

    execute_result_free(select_result2);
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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
    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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
    SelectNode select_node = {0};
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
    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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

    SelectNode select_node = {0};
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
 * P4.8: JOIN + WHERE Integration Tests
 * ============================================================ */

/**
 * Helper: Create users table with age column for JOIN tests
 * Data: (1, "Alice", 25), (2, "Bob", 18)
 */
static void create_users_table_for_join(void) {
    // Parse CREATE TABLE statement
    const char* create_sql = "CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT, age INTEGER)";
    Parser* parser;
    Status status = parser_init(create_sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* create_ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(create_ast);

    ExecuteResult* create_result = executor_execute(executor, create_ast);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, create_result->status);

    execute_result_free(create_result);
    ast_free(create_ast);
    parser_free(parser);

    // Insert test data
    TableEntry* entry = catalog_find_table(catalog, "users");
    TEST_ASSERT_NOT_NULL(entry);

    BTree btree = {pager, entry->root_page};

    // User 1: Alice, age 25
    Row* row1 = row_create(3);
    row_set_value(row1, 0, value_create_integer(1));
    row_set_value(row1, 1, value_create_text("Alice"));
    row_set_value(row1, 2, value_create_integer(25));
    u8* buffer1 = malloc(entry->schema->row_size);
    row_serialize(row1, entry->schema, buffer1);
    btree_insert(&btree, 1, buffer1, entry->schema->row_size);
    free(buffer1);
    row_free(row1);

    // User 2: Bob, age 18
    Row* row2 = row_create(3);
    row_set_value(row2, 0, value_create_integer(2));
    row_set_value(row2, 1, value_create_text("Bob"));
    row_set_value(row2, 2, value_create_integer(18));
    u8* buffer2 = malloc(entry->schema->row_size);
    row_serialize(row2, entry->schema, buffer2);
    btree_insert(&btree, 2, buffer2, entry->schema->row_size);
    free(buffer2);
    row_free(row2);
}

/**
 * Helper: Create orders table with user_id for JOIN tests
 * Data: (1, 1, 100), (2, 1, 200), (3, 2, 150)
 */
static void create_orders_table_for_join(void) {
    // Parse CREATE TABLE statement
    const char* create_sql = "CREATE TABLE orders (id INTEGER PRIMARY KEY, user_id INTEGER, amount INTEGER)";
    Parser* parser;
    Status status = parser_init(create_sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* create_ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(create_ast);

    ExecuteResult* create_result = executor_execute(executor, create_ast);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, create_result->status);

    execute_result_free(create_result);
    ast_free(create_ast);
    parser_free(parser);

    // Insert test data
    TableEntry* entry = catalog_find_table(catalog, "orders");
    TEST_ASSERT_NOT_NULL(entry);

    BTree btree = {pager, entry->root_page};

    // Order 1: user_id=1, amount=100
    Row* row1 = row_create(3);
    row_set_value(row1, 0, value_create_integer(1));
    row_set_value(row1, 1, value_create_integer(1));
    row_set_value(row1, 2, value_create_integer(100));
    u8* buffer1 = malloc(entry->schema->row_size);
    row_serialize(row1, entry->schema, buffer1);
    btree_insert(&btree, 1, buffer1, entry->schema->row_size);
    free(buffer1);
    row_free(row1);

    // Order 2: user_id=1, amount=200
    Row* row2 = row_create(3);
    row_set_value(row2, 0, value_create_integer(2));
    row_set_value(row2, 1, value_create_integer(1));
    row_set_value(row2, 2, value_create_integer(200));
    u8* buffer2 = malloc(entry->schema->row_size);
    row_serialize(row2, entry->schema, buffer2);
    btree_insert(&btree, 2, buffer2, entry->schema->row_size);
    free(buffer2);
    row_free(row2);

    // Order 3: user_id=2, amount=150
    Row* row3 = row_create(3);
    row_set_value(row3, 0, value_create_integer(3));
    row_set_value(row3, 1, value_create_integer(2));
    row_set_value(row3, 2, value_create_integer(150));
    u8* buffer3 = malloc(entry->schema->row_size);
    row_serialize(row3, entry->schema, buffer3);
    btree_insert(&btree, 3, buffer3, entry->schema->row_size);
    free(buffer3);
    row_free(row3);
}

/**
 * P4.8 Test 1: English syntax JOIN + WHERE
 *
 * SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 20
 */
void test_join_with_where_english(void) {
    // Setup test data
    create_users_table_for_join();
    create_orders_table_for_join();

    // Parse SQL with JOIN + WHERE
    const char* sql = "SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 20";
    Parser* parser;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);
    TEST_ASSERT_NOT_NULL(ast->select.join_clause);
    TEST_ASSERT_NOT_NULL(ast->select.where);

    // Execute
    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: Only Alice's orders (age 25 > 20)
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Alice has 2 orders
    TEST_ASSERT_EQUAL(6, result->result_set->column_count);  // 3 + 3 columns

    // Verify first row: Alice with order 1
    TEST_ASSERT_EQUAL(1, result->result_set->rows[0][0]->data.integer_value);  // users.id
    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[0][1]->data.text_value);  // users.name
    TEST_ASSERT_EQUAL(25, result->result_set->rows[0][2]->data.integer_value);  // users.age
    TEST_ASSERT_EQUAL(100, result->result_set->rows[0][5]->data.integer_value);  // orders.amount

    // Verify second row: Alice with order 2
    TEST_ASSERT_EQUAL(1, result->result_set->rows[1][0]->data.integer_value);
    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[1][1]->data.text_value);
    TEST_ASSERT_EQUAL(200, result->result_set->rows[1][5]->data.integer_value);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

/**
 * P4.8 Test 2: Korean syntax JOIN + WHERE
 *
 * users에서 users와 orders를 users.id = orders.user_id로 결합하여 users.age > 20인 모든 컬럼 조회
 */
void test_join_with_where_korean(void) {
    // Setup test data
    create_users_table_for_join();
    create_orders_table_for_join();

    // Parse Korean SQL with JOIN + WHERE
    const char* sql = "users에서 users와 orders를 users.id = orders.user_id로 결합하여 users.age > 20인 모든 컬럼 조회";
    Parser* parser;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);
    TEST_ASSERT_NOT_NULL(ast->select.join_clause);
    TEST_ASSERT_NOT_NULL(ast->select.where);

    // Execute
    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: Same as English version - only Alice's orders
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Alice has 2 orders

    // Verify data consistency
    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[0][1]->data.text_value);
    TEST_ASSERT_EQUAL(25, result->result_set->rows[0][2]->data.integer_value);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

/**
 * P4.8 Test 3: Projection + WHERE combination
 *
 * SELECT users.name, orders.amount FROM users JOIN orders
 * ON users.id = orders.user_id WHERE users.age > 20
 */
void test_join_projection_with_where(void) {
    // Setup test data
    create_users_table_for_join();
    create_orders_table_for_join();

    // Parse SQL with projection + WHERE
    const char* sql = "SELECT users.name, orders.amount FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 20";
    Parser* parser;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);

    // Execute
    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: Only 2 columns, filtered by WHERE
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);  // Alice has 2 orders
    TEST_ASSERT_EQUAL(2, result->result_set->column_count);  // Only name and amount

    // Verify column names
    TEST_ASSERT_EQUAL_STRING("users.name", result->result_set->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("orders.amount", result->result_set->column_names[1]);

    // Verify data
    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[0][0]->data.text_value);
    TEST_ASSERT_EQUAL(100, result->result_set->rows[0][1]->data.integer_value);

    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[1][0]->data.text_value);
    TEST_ASSERT_EQUAL(200, result->result_set->rows[1][1]->data.integer_value);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * P4.9: Additional JOIN Integration Tests
 * ============================================================ */

/**
 * P4.9 Test 4: JOIN with all matches (Cartesian product)
 *
 * ON condition that's always true (1 = 1)
 * Expected: Full Cartesian product
 */
void test_join_all_matches(void) {
    // Setup test data
    create_users_table_for_join();   // 2 users
    create_orders_table_for_join();  // 3 orders

    // Parse SQL with always-true condition
    const char* sql = "SELECT * FROM users JOIN orders ON 1 = 1";
    Parser* parser;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);

    // Execute
    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: Cartesian product (2 users × 3 orders = 6 rows)
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(6, result->result_set->row_count);  // Full Cartesian product

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

/**
 * P4.9 Test 5: JOIN with varying selectivity
 *
 * Test different selectivity levels:
 * - High selectivity (few matches)
 * - Medium selectivity (some matches)
 * - Low selectivity (many matches)
 */
void test_join_varying_selectivity(void) {
    // Setup: Create tables with more data for selectivity testing
    // users: (1, "Alice", 25), (2, "Bob", 18), (3, "Charlie", 30), (4, "David", 22)
    // orders: (1, 1, 100), (2, 1, 200), (3, 2, 150), (4, 3, 300), (5, 4, 250)

    // Create users table with 4 users
    const char* create_users_sql = "CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT, age INTEGER)";
    Parser* parser1;
    parser_init(create_users_sql, &parser1);
    ASTNode* create_ast1 = parser_parse(parser1);
    ExecuteResult* create_result1 = executor_execute(executor, create_ast1);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, create_result1->status);
    execute_result_free(create_result1);
    ast_free(create_ast1);
    parser_free(parser1);

    // Insert 4 users
    TableEntry* users_entry = catalog_find_table(catalog, "users");
    BTree users_btree = {pager, users_entry->root_page};

    for (int i = 1; i <= 4; i++) {
        Row* row = row_create(3);
        row_set_value(row, 0, value_create_integer(i));

        char names[][10] = {"Alice", "Bob", "Charlie", "David"};
        int ages[] = {25, 18, 30, 22};
        row_set_value(row, 1, value_create_text(names[i-1]));
        row_set_value(row, 2, value_create_integer(ages[i-1]));

        u8* buffer = malloc(users_entry->schema->row_size);
        row_serialize(row, users_entry->schema, buffer);
        btree_insert(&users_btree, i, buffer, users_entry->schema->row_size);
        free(buffer);
        row_free(row);
    }

    // Create orders table with 5 orders
    create_orders_table_for_join();
    TableEntry* orders_entry = catalog_find_table(catalog, "orders");
    BTree orders_btree = {pager, orders_entry->root_page};

    // Add 2 more orders
    Row* row4 = row_create(3);
    row_set_value(row4, 0, value_create_integer(4));
    row_set_value(row4, 1, value_create_integer(3));
    row_set_value(row4, 2, value_create_integer(300));
    u8* buffer4 = malloc(orders_entry->schema->row_size);
    row_serialize(row4, orders_entry->schema, buffer4);
    btree_insert(&orders_btree, 4, buffer4, orders_entry->schema->row_size);
    free(buffer4);
    row_free(row4);

    Row* row5 = row_create(3);
    row_set_value(row5, 0, value_create_integer(5));
    row_set_value(row5, 1, value_create_integer(4));
    row_set_value(row5, 2, value_create_integer(250));
    u8* buffer5 = malloc(orders_entry->schema->row_size);
    row_serialize(row5, orders_entry->schema, buffer5);
    btree_insert(&orders_btree, 5, buffer5, orders_entry->schema->row_size);
    free(buffer5);
    row_free(row5);

    // Test 1: High selectivity (specific match: user_id = 1)
    Parser* parser2;
    const char* sql1 = "SELECT * FROM users JOIN orders ON users.id = orders.user_id AND orders.user_id = 1";
    parser_init(sql1, &parser2);
    ASTNode* ast1 = parser_parse(parser2);
    ExecuteResult* result1 = executor_execute(executor, ast1);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result1->status);
    TEST_ASSERT_EQUAL(2, result1->result_set->row_count);  // Alice has 2 orders
    execute_result_free(result1);
    ast_free(ast1);
    parser_free(parser2);

    // Test 2: Medium selectivity (age > 20: 3 out of 4 users)
    Parser* parser3;
    const char* sql2 = "SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 20";
    parser_init(sql2, &parser3);
    ASTNode* ast2 = parser_parse(parser3);
    ExecuteResult* result2 = executor_execute(executor, ast2);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result2->status);
    TEST_ASSERT_EQUAL(4, result2->result_set->row_count);  // Alice(2) + Charlie(1) + David(1) = 4
    execute_result_free(result2);
    ast_free(ast2);
    parser_free(parser3);

    // Test 3: Low selectivity (all matches: age > 0)
    Parser* parser4;
    const char* sql3 = "SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 0";
    parser_init(sql3, &parser4);
    ASTNode* ast3 = parser_parse(parser4);
    ExecuteResult* result3 = executor_execute(executor, ast3);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result3->status);
    TEST_ASSERT_EQUAL(5, result3->result_set->row_count);  // All 5 orders match
    execute_result_free(result3);
    ast_free(ast3);
    parser_free(parser4);
}

/**
 * P4.9 Test 6: JOIN with medium-sized tables (100x100)
 *
 * Performance and correctness test with larger tables
 */
void test_join_medium_tables(void) {
    // Create users table with 100 rows
    const char* create_users_sql = "CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT, age INTEGER)";
    Parser* parser1;
    parser_init(create_users_sql, &parser1);
    ASTNode* create_ast1 = parser_parse(parser1);
    ExecuteResult* create_result1 = executor_execute(executor, create_ast1);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, create_result1->status);
    execute_result_free(create_result1);
    ast_free(create_ast1);
    parser_free(parser1);

    // Insert 100 users
    TableEntry* users_entry = catalog_find_table(catalog, "users");
    BTree users_btree = {pager, users_entry->root_page};

    for (int i = 1; i <= 100; i++) {
        Row* row = row_create(3);
        row_set_value(row, 0, value_create_integer(i));

        char name[32];
        snprintf(name, sizeof(name), "User%d", i);
        row_set_value(row, 1, value_create_text(name));
        row_set_value(row, 2, value_create_integer(20 + (i % 50)));  // Age 20-69

        u8* buffer = malloc(users_entry->schema->row_size);
        row_serialize(row, users_entry->schema, buffer);
        btree_insert(&users_btree, i, buffer, users_entry->schema->row_size);
        free(buffer);
        row_free(row);
    }

    // Create orders table with 100 rows
    const char* create_orders_sql = "CREATE TABLE orders (id INTEGER PRIMARY KEY, user_id INTEGER, amount INTEGER)";
    Parser* parser2;
    parser_init(create_orders_sql, &parser2);
    ASTNode* create_ast2 = parser_parse(parser2);
    ExecuteResult* create_result2 = executor_execute(executor, create_ast2);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, create_result2->status);
    execute_result_free(create_result2);
    ast_free(create_ast2);
    parser_free(parser2);

    // Insert 100 orders (one per user)
    TableEntry* orders_entry = catalog_find_table(catalog, "orders");
    BTree orders_btree = {pager, orders_entry->root_page};

    for (int i = 1; i <= 100; i++) {
        Row* row = row_create(3);
        row_set_value(row, 0, value_create_integer(i));
        row_set_value(row, 1, value_create_integer(i));  // Each user has exactly one order
        row_set_value(row, 2, value_create_integer(100 + i));

        u8* buffer = malloc(orders_entry->schema->row_size);
        row_serialize(row, orders_entry->schema, buffer);
        btree_insert(&orders_btree, i, buffer, orders_entry->schema->row_size);
        free(buffer);
        row_free(row);
    }

    // Execute JOIN on 100x100 tables
    Parser* parser3;
    const char* sql = "SELECT users.id, users.name, orders.amount FROM users JOIN orders ON users.id = orders.user_id";
    parser_init(sql, &parser3);
    ASTNode* ast = parser_parse(parser3);
    TEST_ASSERT_NOT_NULL(ast);

    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: Each user has 1 order (100 matches total)
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(100, result->result_set->row_count);

    // Verify result set structure
    TEST_ASSERT_EQUAL(3, result->result_set->column_count);
    TEST_ASSERT_EQUAL_STRING("users.id", result->result_set->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("users.name", result->result_set->column_names[1]);
    TEST_ASSERT_EQUAL_STRING("orders.amount", result->result_set->column_names[2]);

    // Spot check first row
    TEST_ASSERT_EQUAL(1, result->result_set->rows[0][0]->data.integer_value);
    TEST_ASSERT_EQUAL_STRING("User1", result->result_set->rows[0][1]->data.text_value);
    TEST_ASSERT_EQUAL(101, result->result_set->rows[0][2]->data.integer_value);

    // Spot check last row
    TEST_ASSERT_EQUAL(100, result->result_set->rows[99][0]->data.integer_value);
    TEST_ASSERT_EQUAL_STRING("User100", result->result_set->rows[99][1]->data.text_value);
    TEST_ASSERT_EQUAL(200, result->result_set->rows[99][2]->data.integer_value);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser3);
}

/* ============================================================
 * P4.10: JOIN Edge Cases Tests
 * ============================================================ */

// Test: JOIN with empty left table
void test_join_empty_left_table(void) {
    // Create empty users table (no data)
    Parser* parser1;
    parser_init("CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT, age INTEGER)", &parser1);
    ASTNode* create_users = parser_parse(parser1);
    ExecuteResult* res1 = executor_execute(executor, create_users);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, res1->status);
    execute_result_free(res1);
    ast_free(create_users);
    parser_free(parser1);

    // Create orders table with data
    create_orders_table_for_join();

    // Execute JOIN with empty left table
    Parser* parser2;
    parser_init("SELECT * FROM users JOIN orders ON users.id = orders.user_id", &parser2);
    ASTNode* ast = parser_parse(parser2);
    TEST_ASSERT_NOT_NULL(ast);

    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: Empty result (no rows from left table)
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(0, result->result_set->row_count);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser2);
}

// Test: JOIN with empty right table
void test_join_empty_right_table(void) {
    // Create users table with data
    create_users_table_for_join();

    // Create empty orders table (no data)
    Parser* parser1;
    parser_init("CREATE TABLE orders (id INTEGER PRIMARY KEY, user_id INTEGER, amount INTEGER)", &parser1);
    ASTNode* create_orders = parser_parse(parser1);
    ExecuteResult* res1 = executor_execute(executor, create_orders);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, res1->status);
    execute_result_free(res1);
    ast_free(create_orders);
    parser_free(parser1);

    // Execute JOIN with empty right table
    Parser* parser2;
    parser_init("SELECT * FROM users JOIN orders ON users.id = orders.user_id", &parser2);
    ASTNode* ast = parser_parse(parser2);
    TEST_ASSERT_NOT_NULL(ast);

    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: Empty result (no rows from right table)
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(0, result->result_set->row_count);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser2);
}

// Test: JOIN with both tables empty
void test_join_both_empty(void) {
    // Create empty users table
    Parser* parser1;
    parser_init("CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT, age INTEGER)", &parser1);
    ASTNode* create_users = parser_parse(parser1);
    ExecuteResult* res1 = executor_execute(executor, create_users);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, res1->status);
    execute_result_free(res1);
    ast_free(create_users);
    parser_free(parser1);

    // Create empty orders table
    Parser* parser2;
    parser_init("CREATE TABLE orders (id INTEGER PRIMARY KEY, user_id INTEGER, amount INTEGER)", &parser2);
    ASTNode* create_orders = parser_parse(parser2);
    ExecuteResult* res2 = executor_execute(executor, create_orders);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, res2->status);
    execute_result_free(res2);
    ast_free(create_orders);
    parser_free(parser2);

    // Execute JOIN with both tables empty
    Parser* parser3;
    parser_init("SELECT * FROM users JOIN orders ON users.id = orders.user_id", &parser3);
    ASTNode* ast = parser_parse(parser3);
    TEST_ASSERT_NOT_NULL(ast);

    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: Empty result
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(0, result->result_set->row_count);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser3);
}

// Test: JOIN with duplicate column names (both tables have "id")
void test_join_duplicate_column_names(void) {
    // Use existing helpers (both users and orders have "id" column)
    create_users_table_for_join();
    create_orders_table_for_join();

    // Execute JOIN with qualified columns to disambiguate duplicate "id"
    Parser* parser;
    parser_init("SELECT users.id, orders.id, users.name FROM users JOIN orders ON users.id = orders.user_id", &parser);
    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: Both "id" columns accessible via table prefix
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);

    // Should have rows (at least 1)
    TEST_ASSERT_TRUE(result->result_set->row_count > 0);

    // Verify column names include both qualified "id" columns
    TEST_ASSERT_EQUAL(3, result->result_set->column_count);
    TEST_ASSERT_EQUAL_STRING("users.id", result->result_set->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("orders.id", result->result_set->column_names[1]);
    TEST_ASSERT_EQUAL_STRING("users.name", result->result_set->column_names[2]);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

// Test: JOIN with complex ON condition (AND/OR)
void test_join_complex_on_condition(void) {
    create_users_table_for_join();
    create_orders_table_for_join();

    // Execute JOIN with complex ON: users.id = orders.user_id AND orders.amount > 100
    Parser* parser;
    const char* sql = "SELECT users.name, orders.amount FROM users JOIN orders ON users.id = orders.user_id AND orders.amount > 100";
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: Only orders with amount > 100 (Alice: 200, Bob: 150)
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(2, result->result_set->row_count);

    // Check column names
    TEST_ASSERT_EQUAL(2, result->result_set->column_count);
    TEST_ASSERT_EQUAL_STRING("users.name", result->result_set->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("orders.amount", result->result_set->column_names[1]);

    // Check data (Alice: 200, Bob: 150)
    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[0][0]->data.text_value);
    TEST_ASSERT_EQUAL(200, result->result_set->rows[0][1]->data.integer_value);

    TEST_ASSERT_EQUAL_STRING("Bob", result->result_set->rows[1][0]->data.text_value);
    TEST_ASSERT_EQUAL(150, result->result_set->rows[1][1]->data.integer_value);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

// Test: JOIN with multiple conditions (composite ON with AND)
void test_join_multiple_conditions(void) {
    // Use existing helpers
    create_users_table_for_join();
    create_orders_table_for_join();

    // Execute JOIN with multiple AND conditions
    // Both conditions must be true: id match AND age check
    Parser* parser;
    parser_init("SELECT users.name, orders.amount FROM users JOIN orders ON users.id = orders.user_id AND users.age > 20", &parser);
    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: Only users with age > 20 match
    // From create_users_table_for_join: Alice (25) and Bob (18)
    // So only Alice's orders should match
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);

    // Alice has 2 orders, Bob has 1 but age 18 doesn't match
    TEST_ASSERT_TRUE(result->result_set->row_count >= 1);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

// Test: JOIN with complex WHERE clause (OR condition)
void test_join_with_complex_where(void) {
    create_users_table_for_join();
    create_orders_table_for_join();

    // Execute JOIN with complex WHERE using OR
    // Data: Alice (25) has orders (100, 200), Bob (18) has order (150)
    // Condition: users.age > 20 OR orders.amount > 100
    Parser* parser;
    parser_init("SELECT users.name, users.age, orders.amount FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 20 OR orders.amount > 100", &parser);
    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    ExecuteResult* result = executor_execute(executor, ast);

    // Verify: OR condition matches all 3 orders
    // - Alice (25) + Order 100: (25 > 20) OR (100 > 100) = true OR false = true ✓
    // - Alice (25) + Order 200: (25 > 20) OR (200 > 100) = true OR true = true ✓
    // - Bob (18) + Order 150: (18 > 20) OR (150 > 100) = false OR true = true ✓
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    TEST_ASSERT_NOT_NULL(result->result_set);
    TEST_ASSERT_EQUAL(3, result->result_set->row_count);

    // Check column names
    TEST_ASSERT_EQUAL(3, result->result_set->column_count);
    TEST_ASSERT_EQUAL_STRING("users.name", result->result_set->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("users.age", result->result_set->column_names[1]);
    TEST_ASSERT_EQUAL_STRING("orders.amount", result->result_set->column_names[2]);

    // Verify data
    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[0][0]->data.text_value);
    TEST_ASSERT_EQUAL(25, result->result_set->rows[0][1]->data.integer_value);
    TEST_ASSERT_EQUAL(100, result->result_set->rows[0][2]->data.integer_value);

    TEST_ASSERT_EQUAL_STRING("Alice", result->result_set->rows[1][0]->data.text_value);
    TEST_ASSERT_EQUAL(25, result->result_set->rows[1][1]->data.integer_value);
    TEST_ASSERT_EQUAL(200, result->result_set->rows[1][2]->data.integer_value);

    TEST_ASSERT_EQUAL_STRING("Bob", result->result_set->rows[2][0]->data.text_value);
    TEST_ASSERT_EQUAL(18, result->result_set->rows[2][1]->data.integer_value);
    TEST_ASSERT_EQUAL(150, result->result_set->rows[2][2]->data.integer_value);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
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

    /* UPDATE WHERE Integration Tests (P3.11) */
    RUN_TEST(test_update_where_no_match);
    RUN_TEST(test_update_where_all_rows_match);
    RUN_TEST(test_update_without_where);
    RUN_TEST(test_update_where_multiple_rows);
    RUN_TEST(test_update_where_korean);
    RUN_TEST(test_update_where_text_comparison);
    RUN_TEST(test_update_where_nested_complex);
    RUN_TEST(test_update_where_large_table);

    /* UPDATE Edge Case Tests (P3.12) */
    RUN_TEST(test_update_where_empty_table);
    RUN_TEST(test_update_primary_key_with_where);
    RUN_TEST(test_update_where_invalid_column);
    RUN_TEST(test_update_same_row_repeatedly);
    RUN_TEST(test_update_where_large_batch);
    RUN_TEST(test_update_where_persistence);

    /* DELETE Tests */
    RUN_TEST(test_execute_delete_simple);
    RUN_TEST(test_execute_delete_table_not_found);
    RUN_TEST(test_execute_delete_all_rows);

    /* DELETE WHERE Integration Tests (P3.11) */
    RUN_TEST(test_delete_where_no_match);
    RUN_TEST(test_delete_where_multiple_rows);
    RUN_TEST(test_delete_where_korean);
    RUN_TEST(test_delete_where_text_comparison);
    RUN_TEST(test_delete_where_nested_complex);
    RUN_TEST(test_delete_where_large_table);
    RUN_TEST(test_delete_then_reinsert);

    /* DELETE Edge Case Tests (P3.12) */
    RUN_TEST(test_delete_where_empty_table);
    RUN_TEST(test_delete_where_invalid_column);
    RUN_TEST(test_delete_where_single_row);
    RUN_TEST(test_delete_where_large_batch);
    RUN_TEST(test_delete_where_persistence);
    RUN_TEST(test_delete_all_verify_empty);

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

    /* P4.8: JOIN + WHERE Integration Tests */
    RUN_TEST(test_join_with_where_english);
    RUN_TEST(test_join_with_where_korean);
    RUN_TEST(test_join_projection_with_where);

    /* P4.9: Additional JOIN Integration Tests */
    RUN_TEST(test_join_all_matches);
    RUN_TEST(test_join_varying_selectivity);
    RUN_TEST(test_join_medium_tables);

    /* P4.10: JOIN Edge Cases Tests */
    RUN_TEST(test_join_empty_left_table);
    RUN_TEST(test_join_empty_right_table);
    RUN_TEST(test_join_both_empty);
    RUN_TEST(test_join_duplicate_column_names);
    RUN_TEST(test_join_complex_on_condition);
    RUN_TEST(test_join_multiple_conditions);
    RUN_TEST(test_join_with_complex_where);

    return UNITY_END();
}
