#include "../include/schema.h"
#include "unity/unity.h"
#include <stdlib.h>
#include <string.h>

/* ============================================================
 * Test Setup and Teardown
 * ============================================================ */

void setUp(void) {
    // This function is called before each test
}

void tearDown(void) {
    // This function is called after each test
}

/* ============================================================
 * Helper Functions Tests
 * ============================================================ */

void test_data_type_name(void) {
    TEST_ASSERT_EQUAL_STRING("INTEGER", data_type_name(TYPE_INTEGER));
    TEST_ASSERT_EQUAL_STRING("TEXT", data_type_name(TYPE_TEXT));
    TEST_ASSERT_EQUAL_STRING("UNKNOWN", data_type_name(999));
}

void test_data_type_size(void) {
    TEST_ASSERT_EQUAL(8, data_type_size(TYPE_INTEGER));
    TEST_ASSERT_EQUAL(4004, data_type_size(TYPE_TEXT));  // 4 + 4000
    TEST_ASSERT_EQUAL(0, data_type_size(999));
}

/* ============================================================
 * Schema Creation Tests
 * ============================================================ */

void test_schema_create_simple(void) {
    // CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT)
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };

    TableSchema* schema = schema_create("users", columns, 2);

    TEST_ASSERT_NOT_NULL(schema);
    TEST_ASSERT_EQUAL_STRING("users", schema->table_name);
    TEST_ASSERT_EQUAL(2, schema->column_count);
    TEST_ASSERT_EQUAL(0, schema->primary_key_index);

    // Check first column
    TEST_ASSERT_EQUAL_STRING("id", schema->columns[0].name);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, schema->columns[0].type);
    TEST_ASSERT_TRUE(schema->columns[0].is_primary_key);
    TEST_ASSERT_EQUAL(0, schema->columns[0].offset);

    // Check second column
    TEST_ASSERT_EQUAL_STRING("name", schema->columns[1].name);
    TEST_ASSERT_EQUAL(TYPE_TEXT, schema->columns[1].type);
    TEST_ASSERT_FALSE(schema->columns[1].is_primary_key);
    TEST_ASSERT_EQUAL(8, schema->columns[1].offset);  // After INTEGER (8 bytes)

    // Check row size
    TEST_ASSERT_EQUAL(8 + 4004, schema->row_size);  // INTEGER + TEXT

    schema_free(schema);
}

void test_schema_create_no_primary_key(void) {
    // CREATE TABLE logs (timestamp INTEGER, message TEXT)
    Column columns[] = {
        {.name = "timestamp", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0},
        {.name = "message", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };

    TableSchema* schema = schema_create("logs", columns, 2);

    TEST_ASSERT_NOT_NULL(schema);
    TEST_ASSERT_EQUAL(-1, schema->primary_key_index);

    schema_free(schema);
}

void test_schema_create_multiple_columns(void) {
    // CREATE TABLE products (
    //   id INTEGER PRIMARY KEY,
    //   name TEXT,
    //   price INTEGER,
    //   description TEXT
    // )
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0},
        {.name = "price", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0},
        {.name = "description", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };

    TableSchema* schema = schema_create("products", columns, 4);

    TEST_ASSERT_NOT_NULL(schema);
    TEST_ASSERT_EQUAL(4, schema->column_count);
    TEST_ASSERT_EQUAL(0, schema->primary_key_index);

    // Check offsets
    TEST_ASSERT_EQUAL(0, schema->columns[0].offset);           // id at 0
    TEST_ASSERT_EQUAL(8, schema->columns[1].offset);           // name at 8
    TEST_ASSERT_EQUAL(8 + 4004, schema->columns[2].offset);    // price at 4012
    TEST_ASSERT_EQUAL(8 + 4004 + 8, schema->columns[3].offset); // description at 4020

    // Check row size: INTEGER + TEXT + INTEGER + TEXT
    TEST_ASSERT_EQUAL(8 + 4004 + 8 + 4004, schema->row_size);

    schema_free(schema);
}

void test_schema_create_korean_table_name(void) {
    Column columns[] = {
        {.name = "아이디", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "이름", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };

    TableSchema* schema = schema_create("사용자", columns, 2);

    TEST_ASSERT_NOT_NULL(schema);
    TEST_ASSERT_EQUAL_STRING("사용자", schema->table_name);
    TEST_ASSERT_EQUAL_STRING("아이디", schema->columns[0].name);
    TEST_ASSERT_EQUAL_STRING("이름", schema->columns[1].name);

    schema_free(schema);
}

/* ============================================================
 * Schema Search Tests
 * ============================================================ */

void test_schema_find_column_success(void) {
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0},
        {.name = "age", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };

    TableSchema* schema = schema_create("users", columns, 3);

    Column* found = schema_find_column(schema, "name");
    TEST_ASSERT_NOT_NULL(found);
    TEST_ASSERT_EQUAL_STRING("name", found->name);
    TEST_ASSERT_EQUAL(TYPE_TEXT, found->type);

    schema_free(schema);
}

void test_schema_find_column_not_found(void) {
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };

    TableSchema* schema = schema_create("users", columns, 2);

    Column* found = schema_find_column(schema, "email");
    TEST_ASSERT_NULL(found);

    schema_free(schema);
}

void test_schema_find_column_index(void) {
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0},
        {.name = "age", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };

    TableSchema* schema = schema_create("users", columns, 3);

    TEST_ASSERT_EQUAL(0, schema_find_column_index(schema, "id"));
    TEST_ASSERT_EQUAL(1, schema_find_column_index(schema, "name"));
    TEST_ASSERT_EQUAL(2, schema_find_column_index(schema, "age"));
    TEST_ASSERT_EQUAL(-1, schema_find_column_index(schema, "email"));

    schema_free(schema);
}

void test_schema_get_primary_key(void) {
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };

    TableSchema* schema = schema_create("users", columns, 2);

    Column* pk = schema_get_primary_key(schema);
    TEST_ASSERT_NOT_NULL(pk);
    TEST_ASSERT_EQUAL_STRING("id", pk->name);
    TEST_ASSERT_TRUE(pk->is_primary_key);

    schema_free(schema);
}

void test_schema_get_primary_key_none(void) {
    Column columns[] = {
        {.name = "timestamp", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0},
        {.name = "message", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };

    TableSchema* schema = schema_create("logs", columns, 2);

    Column* pk = schema_get_primary_key(schema);
    TEST_ASSERT_NULL(pk);

    schema_free(schema);
}

/* ============================================================
 * Error Handling Tests
 * ============================================================ */

void test_schema_create_null_table_name(void) {
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0}
    };

    TableSchema* schema = schema_create(NULL, columns, 1);
    TEST_ASSERT_NULL(schema);
}

void test_schema_create_null_columns(void) {
    TableSchema* schema = schema_create("users", NULL, 1);
    TEST_ASSERT_NULL(schema);
}

void test_schema_create_zero_columns(void) {
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0}
    };

    TableSchema* schema = schema_create("users", columns, 0);
    TEST_ASSERT_NULL(schema);
}

void test_schema_free_null(void) {
    // Should not crash
    schema_free(NULL);
}

/* ============================================================
 * Main Test Runner
 * ============================================================ */

int main(void) {
    UNITY_BEGIN();

    /* Helper Functions */
    RUN_TEST(test_data_type_name);
    RUN_TEST(test_data_type_size);

    /* Schema Creation */
    RUN_TEST(test_schema_create_simple);
    RUN_TEST(test_schema_create_no_primary_key);
    RUN_TEST(test_schema_create_multiple_columns);
    RUN_TEST(test_schema_create_korean_table_name);

    /* Schema Search */
    RUN_TEST(test_schema_find_column_success);
    RUN_TEST(test_schema_find_column_not_found);
    RUN_TEST(test_schema_find_column_index);
    RUN_TEST(test_schema_get_primary_key);
    RUN_TEST(test_schema_get_primary_key_none);

    /* Error Handling */
    RUN_TEST(test_schema_create_null_table_name);
    RUN_TEST(test_schema_create_null_columns);
    RUN_TEST(test_schema_create_zero_columns);
    RUN_TEST(test_schema_free_null);

    return UNITY_END();
}
