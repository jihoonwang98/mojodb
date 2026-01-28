#include "../include/catalog.h"
#include "../include/schema.h"
#include "unity/unity.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Test Setup/Teardown */
static const char* TEST_DB_FILE = "test_catalog_index.db";
static Pager* pager = NULL;
static Catalog* catalog = NULL;

void setUp(void) {
    unlink(TEST_DB_FILE);
    pager_open(TEST_DB_FILE, &pager);
    catalog = catalog_init(pager);

    // Create a test table for index tests
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "age", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 3);
    catalog_create_table(catalog, schema);
}

void tearDown(void) {
    catalog_free(catalog);
    catalog = NULL;
    if (pager) {
        pager_close(pager);
        pager = NULL;
    }
    unlink(TEST_DB_FILE);
}

/* Test 1: Basic index creation */
void test_create_index_basic(void) {
    Status status = catalog_create_index(catalog, "idx_age", "users", "age", false, false);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_EQUAL(1, catalog->index_count);

    IndexEntry* index = catalog_find_index(catalog, "idx_age");
    TEST_ASSERT_NOT_NULL(index);
    TEST_ASSERT_EQUAL_STRING("idx_age", index->index_name);
    TEST_ASSERT_EQUAL_STRING("users", index->table_name);
    TEST_ASSERT_EQUAL_STRING("age", index->column_name);
    TEST_ASSERT_FALSE(index->is_unique);
    TEST_ASSERT_FALSE(index->is_primary_key);
    TEST_ASSERT_NOT_EQUAL(INVALID_PAGE_NUM, index->root_page);
}

/* Test 2: Duplicate index name error */
void test_create_index_duplicate_name(void) {
    catalog_create_index(catalog, "idx_age", "users", "age", false, false);

    // Try to create another index with same name
    Status status = catalog_create_index(catalog, "idx_age", "users", "name", false, false);

    TEST_ASSERT_EQUAL(STATUS_ERROR, status);
    TEST_ASSERT_EQUAL(1, catalog->index_count);
}

/* Test 3: Drop index */
void test_drop_index_basic(void) {
    catalog_create_index(catalog, "idx_age", "users", "age", false, false);
    TEST_ASSERT_EQUAL(1, catalog->index_count);

    Status status = catalog_drop_index(catalog, "idx_age");

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_EQUAL(0, catalog->index_count);
    TEST_ASSERT_NULL(catalog_find_index(catalog, "idx_age"));
}

/* Test 4: Drop nonexistent index */
void test_drop_index_nonexistent(void) {
    Status status = catalog_drop_index(catalog, "nonexistent");

    TEST_ASSERT_EQUAL(STATUS_ERROR, status);
}

/* Test 5: Find index by name */
void test_find_index_by_name(void) {
    catalog_create_index(catalog, "idx_age", "users", "age", false, false);
    catalog_create_index(catalog, "idx_name", "users", "name", false, false);

    IndexEntry* index = catalog_find_index(catalog, "idx_name");

    TEST_ASSERT_NOT_NULL(index);
    TEST_ASSERT_EQUAL_STRING("idx_name", index->index_name);
    TEST_ASSERT_EQUAL_STRING("name", index->column_name);
}

/* Test 6: Find index for column (query optimizer) */
void test_find_index_for_column(void) {
    catalog_create_index(catalog, "idx_age", "users", "age", false, false);

    IndexEntry* index = catalog_find_index_for_column(catalog, "users", "age");

    TEST_ASSERT_NOT_NULL(index);
    TEST_ASSERT_EQUAL_STRING("idx_age", index->index_name);

    // Non-indexed column should return NULL
    IndexEntry* no_index = catalog_find_index_for_column(catalog, "users", "name");
    TEST_ASSERT_NULL(no_index);
}

/* Test 7: Serialization with indexes */
void test_catalog_serialize_with_indexes(void) {
    catalog_create_index(catalog, "idx_age", "users", "age", false, false);
    catalog_create_index(catalog, "idx_name", "users", "name", true, false);

    // Force save
    Status save_status = catalog_save(catalog);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, save_status);

    // Free and reload
    catalog_free(catalog);
    catalog = catalog_init(pager);

    // Verify indexes persisted
    TEST_ASSERT_EQUAL(2, catalog->index_count);

    IndexEntry* idx_age = catalog_find_index(catalog, "idx_age");
    TEST_ASSERT_NOT_NULL(idx_age);
    TEST_ASSERT_EQUAL_STRING("age", idx_age->column_name);
    TEST_ASSERT_FALSE(idx_age->is_unique);

    IndexEntry* idx_name = catalog_find_index(catalog, "idx_name");
    TEST_ASSERT_NOT_NULL(idx_name);
    TEST_ASSERT_EQUAL_STRING("name", idx_name->column_name);
    TEST_ASSERT_TRUE(idx_name->is_unique);
}

/* Test 8: Multiple indexes per table */
void test_multiple_indexes_per_table(void) {
    catalog_create_index(catalog, "idx_age", "users", "age", false, false);
    catalog_create_index(catalog, "idx_name", "users", "name", false, false);
    catalog_create_index(catalog, "idx_id_pk", "users", "id", true, true);

    TEST_ASSERT_EQUAL(3, catalog->index_count);

    // Verify all indexes are accessible
    TEST_ASSERT_NOT_NULL(catalog_find_index(catalog, "idx_age"));
    TEST_ASSERT_NOT_NULL(catalog_find_index(catalog, "idx_name"));
    TEST_ASSERT_NOT_NULL(catalog_find_index(catalog, "idx_id_pk"));
}

/* Main test runner */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_create_index_basic);
    RUN_TEST(test_create_index_duplicate_name);
    RUN_TEST(test_drop_index_basic);
    RUN_TEST(test_drop_index_nonexistent);
    RUN_TEST(test_find_index_by_name);
    RUN_TEST(test_find_index_for_column);
    RUN_TEST(test_catalog_serialize_with_indexes);
    RUN_TEST(test_multiple_indexes_per_table);

    return UNITY_END();
}
