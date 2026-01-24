/*
 * Phase 3 Performance Tests (P3.15)
 *
 * Validates WHERE clause performance at scale:
 * - SELECT WHERE with varying selectivity (10,000+ rows)
 * - UPDATE WHERE large batch operations
 * - DELETE WHERE large batch operations
 * - Complex nested WHERE expressions
 * - Short-circuit optimization verification
 * - Performance benchmarking and regression detection
 */

#define _POSIX_C_SOURCE 200809L
#include "../include/executor.h"
#include "../include/catalog.h"
#include "../include/pager.h"
#include "../include/parser.h"
#include "../include/ast.h"
#include "unity/unity.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <stdio.h>

/* ============================================================================
 * Test Setup and Teardown
 * ============================================================================ */

static const char* TEST_DB_FILE = "test_performance.db";
static Pager* pager = NULL;
static Catalog* catalog = NULL;
static Executor* executor = NULL;

void setUp(void) {
    unlink(TEST_DB_FILE);

    Status status = pager_open(TEST_DB_FILE, &pager);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_NOT_NULL(pager);

    catalog = catalog_init(pager);
    TEST_ASSERT_NOT_NULL(catalog);

    executor = executor_init(catalog, pager);
    TEST_ASSERT_NOT_NULL(executor);
}

void tearDown(void) {
    if (executor) {
        executor_free(executor);
        executor = NULL;
    }

    if (catalog) {
        catalog_free(catalog);
        catalog = NULL;
    }

    if (pager) {
        pager_close(pager);
        pager = NULL;
    }

    unlink(TEST_DB_FILE);
}

/* ============================================================================
 * Timing Infrastructure
 * ============================================================================ */

typedef struct {
    struct timespec start;
    struct timespec end;
} Timer;

static void timer_start(Timer* timer) {
    clock_gettime(CLOCK_MONOTONIC, &timer->start);
}

static double timer_end_ms(Timer* timer) {
    clock_gettime(CLOCK_MONOTONIC, &timer->end);
    double ms = (timer->end.tv_sec - timer->start.tv_sec) * 1000.0;
    ms += (timer->end.tv_nsec - timer->start.tv_nsec) / 1000000.0;
    return ms;
}

static void assert_performance(double actual_ms, double max_ms, const char* operation) {
    printf("    Performance: %s took %.2f ms (max: %.2f ms)\n",
           operation, actual_ms, max_ms);

    if (actual_ms > max_ms) {
        char msg[256];
        snprintf(msg, sizeof(msg),
                 "%s took %.2f ms, exceeding max %.2f ms",
                 operation, actual_ms, max_ms);
        TEST_FAIL_MESSAGE(msg);
    }
}

/* ============================================================================
 * Helper Functions
 * ============================================================================ */

/**
 * Execute SQL and assert success
 */
static ExecuteResult* execute_sql_success(const char* sql) {
    Parser* parser = NULL;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    ExecuteResult* result = executor_execute(executor, ast);
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);

    ast_free(ast);
    parser_free(parser);

    return result;
}

/**
 * Create large table and populate with N rows
 */
static void create_large_table(int row_count) {
    // CREATE TABLE
    ExecuteResult* create_result = execute_sql_success(
        "CREATE TABLE large (id INTEGER PRIMARY KEY, value INTEGER, category INTEGER);"
    );
    execute_result_free(create_result);

    // INSERT rows
    char sql[256];
    for (int i = 1; i <= row_count; i++) {
        snprintf(sql, sizeof(sql),
                 "INSERT INTO large VALUES (%d, %d, %d);",
                 i, i * 10, i % 10);
        ExecuteResult* insert_result = execute_sql_success(sql);
        execute_result_free(insert_result);
    }
}

/* ============================================================================
 * Performance Tests
 * ============================================================================ */

/**
 * Test: SELECT WHERE with high selectivity (0.01%) on 10,000 rows
 * Expected: Very fast (<20ms) - should use index + single WHERE eval
 */
void test_select_where_high_selectivity_10k(void) {
    printf("\n  Setting up 10,000 rows...\n");
    create_large_table(10000);

    Timer timer;
    timer_start(&timer);

    // Query: SELECT * FROM large WHERE id = 5000 (1 row out of 10,000)
    ExecuteResult* result = execute_sql_success(
        "SELECT * FROM large WHERE id = 5000;"
    );

    double elapsed = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(1, result->result_set->row_count);
    execute_result_free(result);

    // High selectivity should be very fast
    assert_performance(elapsed, 20.0, "SELECT WHERE id = 5000 (10K rows)");
}

/**
 * Test: SELECT WHERE with medium selectivity (50%) on 10,000 rows
 * Expected: Moderate (<150ms) - table scan + 5000 WHERE evals + result construction
 */
void test_select_where_medium_selectivity_10k(void) {
    printf("\n  Setting up 10,000 rows...\n");
    create_large_table(10000);

    Timer timer;
    timer_start(&timer);

    // Query: SELECT * FROM large WHERE id > 5000 (5000 rows)
    ExecuteResult* result = execute_sql_success(
        "SELECT * FROM large WHERE id > 5000;"
    );

    double elapsed = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(5000, result->result_set->row_count);
    execute_result_free(result);

    assert_performance(elapsed, 150.0, "SELECT WHERE id > 5000 (10K rows)");
}

/**
 * Test: SELECT WHERE with low selectivity (100%) on 10,000 rows
 * Expected: Moderate (<200ms) - table scan + 10000 WHERE evals + result construction
 */
void test_select_where_low_selectivity_10k(void) {
    printf("\n  Setting up 10,000 rows...\n");
    create_large_table(10000);

    Timer timer;
    timer_start(&timer);

    // Query: SELECT * FROM large WHERE id > 0 (all 10,000 rows)
    ExecuteResult* result = execute_sql_success(
        "SELECT * FROM large WHERE id > 0;"
    );

    double elapsed = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(10000, result->result_set->row_count);
    execute_result_free(result);

    assert_performance(elapsed, 200.0, "SELECT WHERE id > 0 (10K rows)");
}

/**
 * Test: UPDATE WHERE large batch (50% of 10,000 rows)
 * Expected: <300ms - table scan + 5000 updates + B-tree reorganization
 */
void test_update_where_large_batch_10k(void) {
    printf("\n  Setting up 10,000 rows...\n");
    create_large_table(10000);

    Timer timer;
    timer_start(&timer);

    // Query: UPDATE large SET value = 999 WHERE id <= 5000 (5000 rows)
    ExecuteResult* result = execute_sql_success(
        "UPDATE large SET value = 999 WHERE id <= 5000;"
    );

    double elapsed = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(5000, result->rows_affected);
    execute_result_free(result);

    assert_performance(elapsed, 300.0, "UPDATE WHERE (5000 rows out of 10K)");

    // Verify updates persisted
    ExecuteResult* verify = execute_sql_success(
        "SELECT * FROM large WHERE value = 999;"
    );
    TEST_ASSERT_EQUAL(5000, verify->result_set->row_count);
    execute_result_free(verify);
}

/**
 * Test: DELETE WHERE large batch (50% of 10,000 rows)
 * Expected: <300ms - table scan + 5000 deletes + B-tree reorganization
 */
void test_delete_where_large_batch_10k(void) {
    printf("\n  Setting up 10,000 rows...\n");
    create_large_table(10000);

    Timer timer;
    timer_start(&timer);

    // Query: DELETE FROM large WHERE id <= 5000 (5000 rows)
    ExecuteResult* result = execute_sql_success(
        "DELETE FROM large WHERE id <= 5000;"
    );

    double elapsed = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(5000, result->rows_affected);
    execute_result_free(result);

    assert_performance(elapsed, 300.0, "DELETE WHERE (5000 rows out of 10K)");

    // Verify remaining rows
    ExecuteResult* verify = execute_sql_success(
        "SELECT * FROM large;"
    );
    TEST_ASSERT_EQUAL(5000, verify->result_set->row_count);
    execute_result_free(verify);
}

/**
 * Test: Complex chained AND WHERE expression
 * Expected: <250ms - multiple AND conditions in sequence
 */
void test_complex_nested_where_performance(void) {
    printf("\n  Setting up 10,000 rows...\n");
    create_large_table(10000);

    Timer timer;
    timer_start(&timer);

    // Query: Multiple AND conditions
    // WHERE id > 1000 AND id < 9000 AND category < 8 AND value > 5000
    ExecuteResult* result = execute_sql_success(
        "SELECT * FROM large WHERE id > 1000 AND id < 9000 AND category < 8 AND value > 5000;"
    );

    double elapsed = timer_end_ms(&timer);

    // id 1001-8999 (7999 rows) with category < 8 (80% of rows)
    // value > 5000 is already satisfied since value = id * 10
    // Expected: ~7999 * 0.8 = ~6400 rows
    TEST_ASSERT_TRUE(result->result_set->row_count >= 6000 &&
                     result->result_set->row_count <= 6800);
    execute_result_free(result);

    assert_performance(elapsed, 250.0, "Complex chained AND WHERE (10K rows)");
}

/**
 * Test: Short-circuit AND optimization
 * Expected: <30ms - should NOT evaluate second condition when first is false
 */
void test_where_short_circuit_and_optimization(void) {
    printf("\n  Setting up 10,000 rows...\n");
    create_large_table(10000);

    Timer timer;
    timer_start(&timer);

    // Query: WHERE id < 0 AND id > 0
    // First condition (id < 0) is always false, so second should NOT be evaluated
    // This should be VERY fast - just table scan with early termination
    ExecuteResult* result = execute_sql_success(
        "SELECT * FROM large WHERE id < 0 AND id > 0;"
    );

    double elapsed = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(0, result->result_set->row_count);
    execute_result_free(result);

    // Should be very fast due to short-circuit
    assert_performance(elapsed, 30.0, "Short-circuit AND (should skip 2nd condition)");
}

/**
 * Test: Short-circuit OR optimization
 * Expected: <150ms - should NOT evaluate second condition when first is true
 */
void test_where_short_circuit_or_optimization(void) {
    printf("\n  Setting up 10,000 rows...\n");
    create_large_table(10000);

    Timer timer;
    timer_start(&timer);

    // Query: WHERE id > 0 OR id < 0
    // First condition (id > 0) is always true for valid rows
    // Second should NOT be evaluated (short-circuit)
    ExecuteResult* result = execute_sql_success(
        "SELECT * FROM large WHERE id > 0 OR id < 0;"
    );

    double elapsed = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(10000, result->result_set->row_count);
    execute_result_free(result);

    assert_performance(elapsed, 150.0, "Short-circuit OR (should skip 2nd condition)");
}

/**
 * Test: WHERE with TEXT comparison on large dataset
 * Expected: <350ms - TEXT comparison is slower than INTEGER
 */
void test_select_where_text_comparison_performance(void) {
    // CREATE TABLE with TEXT
    ExecuteResult* create_result = execute_sql_success(
        "CREATE TABLE text_large (id INTEGER PRIMARY KEY, name TEXT);"
    );
    execute_result_free(create_result);

    // INSERT 5,000 rows (reduced from 10K due to TEXT overhead)
    printf("\n  Setting up 5,000 TEXT rows...\n");
    char sql[256];
    for (int i = 1; i <= 5000; i++) {
        snprintf(sql, sizeof(sql),
                 "INSERT INTO text_large VALUES (%d, 'Name_%04d');",
                 i, i);
        ExecuteResult* insert_result = execute_sql_success(sql);
        execute_result_free(insert_result);
    }

    Timer timer;
    timer_start(&timer);

    // Query: SELECT WHERE name > 'Name_3000' (lexicographic comparison)
    ExecuteResult* result = execute_sql_success(
        "SELECT * FROM text_large WHERE name > 'Name_3000';"
    );

    double elapsed = timer_end_ms(&timer);

    // Name_3000 to Name_5000 = 2000 rows
    TEST_ASSERT_TRUE(result->result_set->row_count >= 1900 &&
                     result->result_set->row_count <= 2100);
    execute_result_free(result);

    assert_performance(elapsed, 350.0, "SELECT WHERE TEXT comparison (5K rows)");
}

/* ============================================================================
 * Main Test Runner
 * ============================================================================ */

int main(void) {
    UNITY_BEGIN();

    printf("\n========================================\n");
    printf("Phase 3 Performance Tests (P3.15)\n");
    printf("========================================\n");

    RUN_TEST(test_select_where_high_selectivity_10k);
    RUN_TEST(test_select_where_medium_selectivity_10k);
    RUN_TEST(test_select_where_low_selectivity_10k);
    RUN_TEST(test_update_where_large_batch_10k);
    RUN_TEST(test_delete_where_large_batch_10k);
    RUN_TEST(test_complex_nested_where_performance);
    RUN_TEST(test_where_short_circuit_and_optimization);
    RUN_TEST(test_where_short_circuit_or_optimization);
    RUN_TEST(test_select_where_text_comparison_performance);

    return UNITY_END();
}
