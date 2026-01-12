#include "../include/catalog.h"
#include "../include/schema.h"
#include "unity/unity.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* ============================================================
 * Test Setup and Teardown
 * ============================================================ */

static const char* TEST_DB_FILE = "test_catalog.db";
static Pager* pager = NULL;

void setUp(void) {
    // Remove old test database if exists
    unlink(TEST_DB_FILE);

    // Create new pager for tests
    Status status = pager_open(TEST_DB_FILE, &pager);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_NOT_NULL(pager);
}

void tearDown(void) {
    // Close pager
    if (pager) {
        pager_close(pager);
        pager = NULL;
    }

    // Remove test database
    unlink(TEST_DB_FILE);
}

/* ============================================================
 * Catalog Initialization Tests
 * ============================================================ */

void test_catalog_init_empty(void) {
    Catalog* catalog = catalog_init(pager);

    TEST_ASSERT_NOT_NULL(catalog);
    TEST_ASSERT_EQUAL(0, catalog_get_table_count(catalog));
    TEST_ASSERT_EQUAL(pager, catalog->pager);

    catalog_free(catalog);
}

void test_catalog_free_null(void) {
    // Should not crash
    catalog_free(NULL);
}

/* ============================================================
 * Table Creation Tests
 * ============================================================ */

void test_catalog_create_table_simple(void) {
    Catalog* catalog = catalog_init(pager);

    // Create schema: (id INTEGER PRIMARY KEY, name TEXT)
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 2);
    TEST_ASSERT_NOT_NULL(schema);

    // Add table to catalog
    Status status = catalog_create_table(catalog, schema);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_EQUAL(1, catalog_get_table_count(catalog));

    catalog_free(catalog);
}

void test_catalog_create_multiple_tables(void) {
    Catalog* catalog = catalog_init(pager);

    // Create first table
    Column columns1[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0}
    };
    TableSchema* schema1 = schema_create("table1", columns1, 1);
    catalog_create_table(catalog, schema1);

    // Create second table
    Column columns2[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "value", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema2 = schema_create("table2", columns2, 2);
    catalog_create_table(catalog, schema2);

    // Create third table
    Column columns3[] = {
        {.name = "key", .type = TYPE_TEXT, .is_primary_key = true, .offset = 0}
    };
    TableSchema* schema3 = schema_create("table3", columns3, 1);
    catalog_create_table(catalog, schema3);

    TEST_ASSERT_EQUAL(3, catalog_get_table_count(catalog));

    catalog_free(catalog);
}

void test_catalog_create_table_duplicate_name(void) {
    Catalog* catalog = catalog_init(pager);

    // Create first table
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0}
    };
    TableSchema* schema1 = schema_create("users", columns, 1);
    Status status1 = catalog_create_table(catalog, schema1);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status1);

    // Try to create second table with same name (should fail)
    TableSchema* schema2 = schema_create("users", columns, 1);
    Status status2 = catalog_create_table(catalog, schema2);
    TEST_ASSERT_EQUAL(STATUS_ERROR, status2);
    TEST_ASSERT_EQUAL(1, catalog_get_table_count(catalog));

    // schema2 was not added, so we need to free it
    schema_free(schema2);

    catalog_free(catalog);
}

void test_catalog_create_table_korean_name(void) {
    Catalog* catalog = catalog_init(pager);

    // Create table with Korean name: 사용자
    Column columns[] = {
        {.name = "아이디", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "이름", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("사용자", columns, 2);
    Status status = catalog_create_table(catalog, schema);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_EQUAL(1, catalog_get_table_count(catalog));

    catalog_free(catalog);
}

/* ============================================================
 * Table Lookup Tests
 * ============================================================ */

void test_catalog_find_table_success(void) {
    Catalog* catalog = catalog_init(pager);

    // Create table
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 1);
    catalog_create_table(catalog, schema);

    // Find table
    TableEntry* entry = catalog_find_table(catalog, "users");
    TEST_ASSERT_NOT_NULL(entry);
    TEST_ASSERT_NOT_NULL(entry->schema);
    TEST_ASSERT_EQUAL_STRING("users", entry->schema->table_name);
    TEST_ASSERT_NOT_EQUAL(INVALID_PAGE_NUM, entry->root_page);

    catalog_free(catalog);
}

void test_catalog_find_table_not_found(void) {
    Catalog* catalog = catalog_init(pager);

    // Try to find non-existent table
    TableEntry* entry = catalog_find_table(catalog, "nonexistent");
    TEST_ASSERT_NULL(entry);

    catalog_free(catalog);
}

void test_catalog_find_table_korean(void) {
    Catalog* catalog = catalog_init(pager);

    // Create table with Korean name
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0}
    };
    TableSchema* schema = schema_create("주문", columns, 1);
    catalog_create_table(catalog, schema);

    // Find table by Korean name
    TableEntry* entry = catalog_find_table(catalog, "주문");
    TEST_ASSERT_NOT_NULL(entry);
    TEST_ASSERT_EQUAL_STRING("주문", entry->schema->table_name);

    catalog_free(catalog);
}

/* ============================================================
 * Table Drop Tests
 * ============================================================ */

void test_catalog_drop_table_success(void) {
    Catalog* catalog = catalog_init(pager);

    // Create table
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 1);
    catalog_create_table(catalog, schema);
    TEST_ASSERT_EQUAL(1, catalog_get_table_count(catalog));

    // Drop table
    Status status = catalog_drop_table(catalog, "users");
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_EQUAL(0, catalog_get_table_count(catalog));

    // Verify table is gone
    TableEntry* entry = catalog_find_table(catalog, "users");
    TEST_ASSERT_NULL(entry);

    catalog_free(catalog);
}

void test_catalog_drop_table_not_found(void) {
    Catalog* catalog = catalog_init(pager);

    // Try to drop non-existent table
    Status status = catalog_drop_table(catalog, "nonexistent");
    TEST_ASSERT_EQUAL(STATUS_ERROR, status);

    catalog_free(catalog);
}

void test_catalog_drop_table_multiple(void) {
    Catalog* catalog = catalog_init(pager);

    // Create three tables
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0}
    };
    TableSchema* schema1 = schema_create("table1", columns, 1);
    TableSchema* schema2 = schema_create("table2", columns, 1);
    TableSchema* schema3 = schema_create("table3", columns, 1);
    catalog_create_table(catalog, schema1);
    catalog_create_table(catalog, schema2);
    catalog_create_table(catalog, schema3);
    TEST_ASSERT_EQUAL(3, catalog_get_table_count(catalog));

    // Drop middle table
    catalog_drop_table(catalog, "table2");
    TEST_ASSERT_EQUAL(2, catalog_get_table_count(catalog));

    // Verify table2 is gone, others remain
    TEST_ASSERT_NULL(catalog_find_table(catalog, "table2"));
    TEST_ASSERT_NOT_NULL(catalog_find_table(catalog, "table1"));
    TEST_ASSERT_NOT_NULL(catalog_find_table(catalog, "table3"));

    catalog_free(catalog);
}

/* ============================================================
 * Persistence Tests
 * ============================================================ */

void test_catalog_persistence(void) {
    // Create catalog and add tables
    {
        Catalog* catalog = catalog_init(pager);

        Column columns[] = {
            {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
            {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
        };
        TableSchema* schema1 = schema_create("users", columns, 2);
        TableSchema* schema2 = schema_create("orders", columns, 2);

        catalog_create_table(catalog, schema1);
        catalog_create_table(catalog, schema2);

        TEST_ASSERT_EQUAL(2, catalog_get_table_count(catalog));

        // Save catalog
        Status status = catalog_save(catalog);
        TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

        catalog_free(catalog);
    }

    // Close and reopen database
    pager_close(pager);
    Status status = pager_open(TEST_DB_FILE, &pager);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Load catalog and verify tables
    {
        Catalog* catalog = catalog_init(pager);

        TEST_ASSERT_EQUAL(2, catalog_get_table_count(catalog));

        TableEntry* entry1 = catalog_find_table(catalog, "users");
        TEST_ASSERT_NOT_NULL(entry1);
        TEST_ASSERT_EQUAL_STRING("users", entry1->schema->table_name);
        TEST_ASSERT_EQUAL(2, entry1->schema->column_count);

        TableEntry* entry2 = catalog_find_table(catalog, "orders");
        TEST_ASSERT_NOT_NULL(entry2);
        TEST_ASSERT_EQUAL_STRING("orders", entry2->schema->table_name);

        catalog_free(catalog);
    }
}

/* ============================================================
 * Main Test Runner
 * ============================================================ */

int main(void) {
    UNITY_BEGIN();

    /* Initialization Tests */
    RUN_TEST(test_catalog_init_empty);
    RUN_TEST(test_catalog_free_null);

    /* Table Creation Tests */
    RUN_TEST(test_catalog_create_table_simple);
    RUN_TEST(test_catalog_create_multiple_tables);
    RUN_TEST(test_catalog_create_table_duplicate_name);
    RUN_TEST(test_catalog_create_table_korean_name);

    /* Table Lookup Tests */
    RUN_TEST(test_catalog_find_table_success);
    RUN_TEST(test_catalog_find_table_not_found);
    RUN_TEST(test_catalog_find_table_korean);

    /* Table Drop Tests */
    RUN_TEST(test_catalog_drop_table_success);
    RUN_TEST(test_catalog_drop_table_not_found);
    RUN_TEST(test_catalog_drop_table_multiple);

    /* Persistence Tests */
    RUN_TEST(test_catalog_persistence);

    return UNITY_END();
}
