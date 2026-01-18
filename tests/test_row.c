#define _POSIX_C_SOURCE 200809L
#include "../include/row.h"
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
 * Value Tests
 * ============================================================ */

void test_value_create_integer(void) {
    Value* value = value_create_integer(42);

    TEST_ASSERT_NOT_NULL(value);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, value->type);
    TEST_ASSERT_EQUAL(42, value->data.integer_value);

    value_free(value);
}

void test_value_create_text(void) {
    Value* value = value_create_text("Hello, World!");

    TEST_ASSERT_NOT_NULL(value);
    TEST_ASSERT_EQUAL(TYPE_TEXT, value->type);
    TEST_ASSERT_NOT_NULL(value->data.text_value);
    TEST_ASSERT_EQUAL_STRING("Hello, World!", value->data.text_value);

    value_free(value);
}

void test_value_create_text_korean(void) {
    Value* value = value_create_text("안녕하세요");

    TEST_ASSERT_NOT_NULL(value);
    TEST_ASSERT_EQUAL(TYPE_TEXT, value->type);
    TEST_ASSERT_EQUAL_STRING("안녕하세요", value->data.text_value);

    value_free(value);
}

void test_value_create_text_empty(void) {
    Value* value = value_create_text("");

    TEST_ASSERT_NOT_NULL(value);
    TEST_ASSERT_EQUAL(TYPE_TEXT, value->type);
    TEST_ASSERT_EQUAL_STRING("", value->data.text_value);

    value_free(value);
}

void test_value_free_null(void) {
    // Should not crash
    value_free(NULL);
}

/* ============================================================
 * Row Tests
 * ============================================================ */

void test_row_create(void) {
    Row* row = row_create(3);

    TEST_ASSERT_NOT_NULL(row);
    TEST_ASSERT_EQUAL(3, row->value_count);
    TEST_ASSERT_NOT_NULL(row->values);

    row_free(row);
}

void test_row_free_null(void) {
    // Should not crash
    row_free(NULL);
}

void test_row_get_value(void) {
    Row* row = row_create(2);
    row->values[0].type = TYPE_INTEGER;
    row->values[0].data.integer_value = 100;
    row->values[1].type = TYPE_TEXT;
    row->values[1].data.text_value = strdup("test");

    Value* val0 = row_get_value(row, 0);
    TEST_ASSERT_NOT_NULL(val0);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, val0->type);
    TEST_ASSERT_EQUAL(100, val0->data.integer_value);

    Value* val1 = row_get_value(row, 1);
    TEST_ASSERT_NOT_NULL(val1);
    TEST_ASSERT_EQUAL(TYPE_TEXT, val1->type);
    TEST_ASSERT_EQUAL_STRING("test", val1->data.text_value);

    // Out of bounds
    Value* val2 = row_get_value(row, 2);
    TEST_ASSERT_NULL(val2);

    row_free(row);
}

/* ============================================================
 * Serialization Tests
 * ============================================================ */

void test_row_serialize_integer_only(void) {
    // Schema: (id INTEGER, age INTEGER)
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "age", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 2);

    // Row: (1, 25)
    Row* row = row_create(2);
    row->values[0].type = TYPE_INTEGER;
    row->values[0].data.integer_value = 1;
    row->values[1].type = TYPE_INTEGER;
    row->values[1].data.integer_value = 25;

    // Serialize
    u8* buffer = calloc(1, schema->row_size);
    Status status = row_serialize(row, schema, buffer);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Verify buffer contents (little-endian)
    // First INTEGER: 1
    TEST_ASSERT_EQUAL(1, buffer[0]);
    TEST_ASSERT_EQUAL(0, buffer[1]);
    TEST_ASSERT_EQUAL(0, buffer[7]);

    // Second INTEGER: 25
    TEST_ASSERT_EQUAL(25, buffer[8]);
    TEST_ASSERT_EQUAL(0, buffer[9]);
    TEST_ASSERT_EQUAL(0, buffer[15]);

    free(buffer);
    row_free(row);
    schema_free(schema);
}

void test_row_serialize_text_only(void) {
    // Schema: (name TEXT)
    Column columns[] = {
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 1);

    // Row: ('Alice')
    Row* row = row_create(1);
    row->values[0].type = TYPE_TEXT;
    row->values[0].data.text_value = strdup("Alice");

    // Serialize
    u8* buffer = calloc(1, schema->row_size);
    Status status = row_serialize(row, schema, buffer);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Verify buffer contents
    // Length: 5 (little-endian)
    TEST_ASSERT_EQUAL(5, buffer[0]);
    TEST_ASSERT_EQUAL(0, buffer[1]);
    TEST_ASSERT_EQUAL(0, buffer[2]);
    TEST_ASSERT_EQUAL(0, buffer[3]);

    // Text: "Alice"
    TEST_ASSERT_EQUAL('A', buffer[4]);
    TEST_ASSERT_EQUAL('l', buffer[5]);
    TEST_ASSERT_EQUAL('i', buffer[6]);
    TEST_ASSERT_EQUAL('c', buffer[7]);
    TEST_ASSERT_EQUAL('e', buffer[8]);

    free(buffer);
    row_free(row);
    schema_free(schema);
}

void test_row_serialize_mixed_types(void) {
    // Schema: (id INTEGER, name TEXT, age INTEGER)
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0},
        {.name = "age", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 3);

    // Row: (1, 'Bob', 30)
    Row* row = row_create(3);
    row->values[0].type = TYPE_INTEGER;
    row->values[0].data.integer_value = 1;
    row->values[1].type = TYPE_TEXT;
    row->values[1].data.text_value = strdup("Bob");
    row->values[2].type = TYPE_INTEGER;
    row->values[2].data.integer_value = 30;

    // Serialize
    u8* buffer = calloc(1, schema->row_size);
    Status status = row_serialize(row, schema, buffer);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    free(buffer);
    row_free(row);
    schema_free(schema);
}

void test_row_serialize_korean_text(void) {
    // Schema: (name TEXT)
    Column columns[] = {
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 1);

    // Row: ('홍길동')
    Row* row = row_create(1);
    row->values[0].type = TYPE_TEXT;
    row->values[0].data.text_value = strdup("홍길동");

    // Serialize
    u8* buffer = calloc(1, schema->row_size);
    Status status = row_serialize(row, schema, buffer);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Verify length (홍길동 = 9 bytes in UTF-8)
    u32 length = buffer[0] | (buffer[1] << 8) | (buffer[2] << 16) | (buffer[3] << 24);
    TEST_ASSERT_EQUAL(9, length);

    free(buffer);
    row_free(row);
    schema_free(schema);
}

/* ============================================================
 * Deserialization Tests
 * ============================================================ */

void test_row_deserialize_integer_only(void) {
    // Schema: (id INTEGER, age INTEGER)
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "age", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 2);

    // Create buffer with: (1, 25)
    u8* buffer = calloc(1, schema->row_size);
    buffer[0] = 1;   // id = 1 (little-endian)
    buffer[8] = 25;  // age = 25 (little-endian)

    // Deserialize
    Row* row = row_deserialize(buffer, schema);

    TEST_ASSERT_NOT_NULL(row);
    TEST_ASSERT_EQUAL(2, row->value_count);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, row->values[0].type);
    TEST_ASSERT_EQUAL(1, row->values[0].data.integer_value);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, row->values[1].type);
    TEST_ASSERT_EQUAL(25, row->values[1].data.integer_value);

    free(buffer);
    row_free(row);
    schema_free(schema);
}

void test_row_deserialize_text_only(void) {
    // Schema: (name TEXT)
    Column columns[] = {
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 1);

    // Create buffer with: ('Alice')
    u8* buffer = calloc(1, schema->row_size);
    buffer[0] = 5;  // length = 5
    memcpy(buffer + 4, "Alice", 5);

    // Deserialize
    Row* row = row_deserialize(buffer, schema);

    TEST_ASSERT_NOT_NULL(row);
    TEST_ASSERT_EQUAL(1, row->value_count);
    TEST_ASSERT_EQUAL(TYPE_TEXT, row->values[0].type);
    TEST_ASSERT_EQUAL_STRING("Alice", row->values[0].data.text_value);

    free(buffer);
    row_free(row);
    schema_free(schema);
}

void test_row_deserialize_mixed_types(void) {
    // Schema: (id INTEGER, name TEXT, age INTEGER)
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0},
        {.name = "age", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 3);

    // Create buffer with: (1, 'Bob', 30)
    u8* buffer = calloc(1, schema->row_size);
    buffer[0] = 1;              // id = 1
    buffer[8] = 3;              // name length = 3
    memcpy(buffer + 12, "Bob", 3);
    buffer[4012] = 30;          // age = 30 (offset: 8 + 4004 for TEXT field)

    // Deserialize
    Row* row = row_deserialize(buffer, schema);

    TEST_ASSERT_NOT_NULL(row);
    TEST_ASSERT_EQUAL(3, row->value_count);
    TEST_ASSERT_EQUAL(1, row->values[0].data.integer_value);
    TEST_ASSERT_EQUAL_STRING("Bob", row->values[1].data.text_value);
    TEST_ASSERT_EQUAL(30, row->values[2].data.integer_value);

    free(buffer);
    row_free(row);
    schema_free(schema);
}

/* ============================================================
 * Round-trip Tests
 * ============================================================ */

void test_row_round_trip_simple(void) {
    // Schema: (id INTEGER, name TEXT)
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 2);

    // Original row: (1, 'Alice')
    Row* original = row_create(2);
    original->values[0].type = TYPE_INTEGER;
    original->values[0].data.integer_value = 1;
    original->values[1].type = TYPE_TEXT;
    original->values[1].data.text_value = strdup("Alice");

    // Serialize
    u8* buffer = calloc(1, schema->row_size);
    Status status = row_serialize(original, schema, buffer);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Deserialize
    Row* deserialized = row_deserialize(buffer, schema);
    TEST_ASSERT_NOT_NULL(deserialized);

    // Verify values match
    TEST_ASSERT_EQUAL(original->values[0].data.integer_value,
                     deserialized->values[0].data.integer_value);
    TEST_ASSERT_EQUAL_STRING(original->values[1].data.text_value,
                            deserialized->values[1].data.text_value);

    free(buffer);
    row_free(original);
    row_free(deserialized);
    schema_free(schema);
}

void test_row_round_trip_korean(void) {
    // Schema: (id INTEGER, name TEXT)
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 2);

    // Original row: (1, '홍길동')
    Row* original = row_create(2);
    original->values[0].type = TYPE_INTEGER;
    original->values[0].data.integer_value = 1;
    original->values[1].type = TYPE_TEXT;
    original->values[1].data.text_value = strdup("홍길동");

    // Serialize
    u8* buffer = calloc(1, schema->row_size);
    row_serialize(original, schema, buffer);

    // Deserialize
    Row* deserialized = row_deserialize(buffer, schema);

    // Verify Korean text preserved
    TEST_ASSERT_EQUAL_STRING("홍길동", deserialized->values[1].data.text_value);

    free(buffer);
    row_free(original);
    row_free(deserialized);
    schema_free(schema);
}

void test_row_round_trip_empty_text(void) {
    // Schema: (name TEXT)
    Column columns[] = {
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 1);

    // Original row: ('')
    Row* original = row_create(1);
    original->values[0].type = TYPE_TEXT;
    original->values[0].data.text_value = strdup("");

    // Serialize
    u8* buffer = calloc(1, schema->row_size);
    row_serialize(original, schema, buffer);

    // Deserialize
    Row* deserialized = row_deserialize(buffer, schema);

    // Verify empty string preserved
    TEST_ASSERT_EQUAL_STRING("", deserialized->values[0].data.text_value);

    free(buffer);
    row_free(original);
    row_free(deserialized);
    schema_free(schema);
}

/* ============================================================
 * Main Test Runner
 * ============================================================ */

int main(void) {
    UNITY_BEGIN();

    /* Value Tests */
    RUN_TEST(test_value_create_integer);
    RUN_TEST(test_value_create_text);
    RUN_TEST(test_value_create_text_korean);
    RUN_TEST(test_value_create_text_empty);
    RUN_TEST(test_value_free_null);

    /* Row Tests */
    RUN_TEST(test_row_create);
    RUN_TEST(test_row_free_null);
    RUN_TEST(test_row_get_value);

    /* Serialization Tests */
    RUN_TEST(test_row_serialize_integer_only);
    RUN_TEST(test_row_serialize_text_only);
    RUN_TEST(test_row_serialize_mixed_types);
    RUN_TEST(test_row_serialize_korean_text);

    /* Deserialization Tests */
    RUN_TEST(test_row_deserialize_integer_only);
    RUN_TEST(test_row_deserialize_text_only);
    RUN_TEST(test_row_deserialize_mixed_types);

    /* Round-trip Tests */
    RUN_TEST(test_row_round_trip_simple);
    RUN_TEST(test_row_round_trip_korean);
    RUN_TEST(test_row_round_trip_empty_text);

    return UNITY_END();
}
