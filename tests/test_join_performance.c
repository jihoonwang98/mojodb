/**
 * test_join_performance.c
 *
 * JOIN Performance Baseline Tests for Phase 4.11
 *
 * This file establishes critical performance baselines for Nested Loop Join
 * implementation, which will be used to demonstrate Phase 5 INDEX optimization
 * improvements.
 *
 * Key Metrics:
 * - Nested Loop Join: O(n×m) complexity verification
 * - Baseline measurements for Phase 5 comparison
 * - Varying selectivity: Performance under different join conditions
 * - JOIN + WHERE: Combined operation overhead
 */

#define _POSIX_C_SOURCE 200809L
#include "unity/unity.h"
#include "join_executor.h"
#include "catalog.h"
#include "pager.h"
#include "executor.h"
#include "parser.h"
#include "ast.h"
#include "schema.h"
#include "row.h"
#include "btree.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

/* ============================================================================
 * Global Test State
 * ============================================================================ */

static Catalog* catalog = NULL;
static Pager* pager = NULL;
static const char* test_db_file = "test_join_perf.db";

/* ============================================================================
 * Timer Infrastructure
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

static void assert_performance_with_explanation(double actual_ms, double max_ms,
                                                const char* operation, const char* context) {
    printf("    Performance: %s took %.2f ms (max: %.2f ms) - %s\n",
           operation, actual_ms, max_ms, context);

    if (actual_ms > max_ms) {
        char msg[512];
        snprintf(msg, sizeof(msg),
                 "%s took %.2f ms, exceeding max %.2f ms. %s",
                 operation, actual_ms, max_ms, context);
        TEST_FAIL_MESSAGE(msg);
    }
}

/* ============================================================================
 * Helper Functions
 * ============================================================================ */

/**
 * Creates a large test table with 3 columns: (id, value, category)
 * Uses direct BTree insertion for fast setup
 */
static void create_large_test_table(const char* table_name, int row_count, int id_offset) {
    // Schema: (id INTEGER PRIMARY KEY, value INTEGER, category INTEGER)
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "value", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0},
        {.name = "category", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create(table_name, columns, 3);
    TEST_ASSERT_NOT_NULL(schema);

    Status status = catalog_create_table(catalog, schema);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Fast BTree insertion
    if (row_count > 0) {
        TableEntry* entry = catalog_find_table(catalog, table_name);
        TEST_ASSERT_NOT_NULL(entry);

        BTree btree = {pager, entry->root_page};
        for (int i = 1; i <= row_count; i++) {
            Row* row = row_create(3);
            row_set_value(row, 0, value_create_integer(id_offset + i));
            row_set_value(row, 1, value_create_integer(i * 10));
            row_set_value(row, 2, value_create_integer(i % 10));

            u8* buffer = malloc(entry->schema->row_size);
            row_serialize(row, entry->schema, buffer);
            btree_insert(&btree, id_offset + i, buffer, entry->schema->row_size);

            free(buffer);
            row_free(row);
        }
    }
}

/**
 * Executes SQL statement and asserts success
 */
static ExecuteResult* execute_sql_success(const char* sql) {
    Parser* parser = NULL;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL_MESSAGE(STATUS_SUCCESS, status, sql);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL_MESSAGE(ast, sql);

    Executor* executor = executor_init(catalog, pager);
    TEST_ASSERT_NOT_NULL(executor);

    ExecuteResult* result = executor_execute(executor, ast);
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL_MESSAGE(STATUS_SUCCESS, result->status, sql);

    ast_free(ast);
    executor_free(executor);
    parser_free(parser);
    return result;
}

/* ============================================================================
 * Unity Setup/Teardown
 * ============================================================================ */

void setUp(void) {
    unlink(test_db_file);

    Status status = pager_open(test_db_file, &pager);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_NOT_NULL(pager);

    catalog = catalog_init(pager);
    TEST_ASSERT_NOT_NULL(catalog);
}

void tearDown(void) {
    if (catalog) {
        catalog_free(catalog);
        catalog = NULL;
    }
    if (pager) {
        pager_close(pager);
        pager = NULL;
    }
    unlink(test_db_file);
}

/* ============================================================================
 * Test 1: Nested Loop Complexity Verification
 * ============================================================================ */

/**
 * Verifies that Nested Loop Join exhibits O(n×m) complexity.
 *
 * Tests two scales to demonstrate quadratic scaling:
 * - 100×100 = 10,000 comparisons (baseline)
 * - 316×316 ≈ 100,000 comparisons (~10x baseline)
 * - 1,000×1,000 = 1,000,000 comparisons (~100x baseline)
 *
 * Expected behavior: Execution time should scale quadratically with input size.
 */
void test_nested_loop_complexity_verification(void) {
    printf("\n=== Test 1: Nested Loop Complexity Verification ===\n");

    Timer timer;
    double time_100, time_316, time_1k;

    // Test 1: 100×100 JOIN
    printf("\n[1/3] Testing 100×100 JOIN...\n");
    create_large_test_table("t1_small", 100, 0);
    create_large_test_table("t2_small", 100, 0);

    timer_start(&timer);
    ExecuteResult* result = execute_sql_success(
        "SELECT * FROM t1_small JOIN t2_small ON t1_small.id = t2_small.id"
    );
    time_100 = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(100, result->result_set->row_count);
    printf("    Result: 100 rows in %.2f ms\n", time_100);
    execute_result_free(result);

    assert_performance_with_explanation(time_100, 50.0, "100×100 JOIN",
                                       "Baseline for complexity analysis");

    // Test 2: 316×316 JOIN (sqrt(100K) ≈ 316)
    printf("\n[2/3] Testing 316×316 JOIN...\n");
    create_large_test_table("t1_medium", 316, 0);
    create_large_test_table("t2_medium", 316, 0);

    timer_start(&timer);
    result = execute_sql_success(
        "SELECT * FROM t1_medium JOIN t2_medium ON t1_medium.id = t2_medium.id"
    );
    time_316 = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(316, result->result_set->row_count);
    printf("    Result: 316 rows in %.2f ms\n", time_316);
    execute_result_free(result);

    assert_performance_with_explanation(time_316, 200.0, "316×316 JOIN",
                                       "Should be ~10x slower than 100×100");

    // Test 3: 1,000×1,000 JOIN
    printf("\n[3/3] Testing 1,000×1,000 JOIN...\n");
    create_large_test_table("t1_large", 1000, 0);
    create_large_test_table("t2_large", 1000, 0);

    timer_start(&timer);
    result = execute_sql_success(
        "SELECT * FROM t1_large JOIN t2_large ON t1_large.id = t2_large.id"
    );
    time_1k = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(1000, result->result_set->row_count);
    printf("    Result: 1,000 rows in %.2f ms\n", time_1k);
    execute_result_free(result);

    assert_performance_with_explanation(time_1k, 650.0, "1,000×1,000 JOIN",
                                       "Should be ~100x slower than 100×100");

    // Complexity analysis
    printf("\n--- Complexity Analysis ---\n");
    double ratio_316 = time_316 / time_100;
    double ratio_1k = time_1k / time_100;

    printf("    100×100 baseline: %.2f ms\n", time_100);
    printf("    316×316 time: %.2f ms (%.1fx baseline)\n", time_316, ratio_316);
    printf("    1,000×1,000 time: %.2f ms (%.1fx baseline)\n", time_1k, ratio_1k);

    printf("\n    Expected ratios (theoretical O(n²)):\n");
    printf("      316×316 = 10x baseline\n");
    printf("      1,000×1,000 = 100x baseline\n");

    printf("\n    Observed ratios:\n");
    printf("      316×316 = %.1fx baseline\n", ratio_316);
    printf("      1,000×1,000 = %.1fx baseline\n", ratio_1k);

    // Verify quadratic scaling (allow for variance)
    TEST_ASSERT_TRUE_MESSAGE(ratio_316 >= 5.0 && ratio_316 <= 20.0,
                            "316×316 JOIN should be ~10x slower (5-20x range)");

    TEST_ASSERT_TRUE_MESSAGE(ratio_1k >= 50.0 && ratio_1k <= 200.0,
                            "1K×1K JOIN should be ~100x slower (50-200x range)");

    printf("\n✓ O(n×m) complexity verified!\n");
}

/* ============================================================================
 * Test 2: Baseline Performance Measurement
 * ============================================================================ */

/**
 * Establishes baseline performance metrics for different JOIN sizes.
 * These will be used for Phase 5 comparison.
 */
void test_join_performance_baseline(void) {
    printf("\n=== Test 2: JOIN Performance Baseline ===\n");

    Timer timer;

    // Test 1K×1K JOIN
    printf("\n[Baseline] Creating 1,000×1,000 test tables...\n");
    create_large_test_table("baseline_a", 1000, 0);
    create_large_test_table("baseline_b", 1000, 0);

    printf("[Baseline] Executing JOIN query...\n");
    timer_start(&timer);

    ExecuteResult* result = execute_sql_success(
        "SELECT * FROM baseline_a JOIN baseline_b ON baseline_a.id = baseline_b.id"
    );

    double baseline_ms = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(1000, result->result_set->row_count);
    printf("    Result: 1,000 rows returned\n");
    execute_result_free(result);

    printf("\n");
    printf("=============================================\n");
    printf("  BASELINE METRIC: %.2f ms\n", baseline_ms);
    printf("=============================================\n");
    printf("  Dataset: 1,000 × 1,000 rows\n");
    printf("  Expected range: 50-300 ms\n");
    printf("  Phase 5 target: <5 ms (50x+ faster)\n");
    printf("=============================================\n");
    printf("\n");

    printf("BASELINE_METRIC: 1K_x_1K_JOIN = %.2f ms\n", baseline_ms);

    assert_performance_with_explanation(baseline_ms, 600.0, "1K×1K JOIN Baseline",
                                       "Critical metric for Phase 5 comparison");

    printf("\n✓ Baseline established: %.2f ms\n", baseline_ms);
}

/* ============================================================================
 * Test 3: Varying Selectivity Performance
 * ============================================================================ */

/**
 * Analyzes how JOIN performance varies with different selectivity levels.
 */
void test_join_performance_varying_selectivity(void) {
    printf("\n=== Test 3: Varying Selectivity Performance ===\n");

    printf("\n[Setup] Creating 500×500 test tables...\n");
    create_large_test_table("sel_a", 500, 0);
    create_large_test_table("sel_b", 500, 0);

    Timer timer;
    ExecuteResult* result;

    // High selectivity (1 match)
    printf("\n[1/4] High selectivity (1 match)...\n");
    timer_start(&timer);
    result = execute_sql_success(
        "SELECT * FROM sel_a JOIN sel_b ON sel_a.id = sel_b.id WHERE sel_a.id = 250"
    );
    double time_high = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(1, result->result_set->row_count);
    printf("    Result: 1 row in %.2f ms\n", time_high);
    execute_result_free(result);

    // Medium selectivity (50 matches)
    printf("\n[2/4] Medium selectivity (~50 matches)...\n");
    timer_start(&timer);
    result = execute_sql_success(
        "SELECT * FROM sel_a JOIN sel_b ON sel_a.id = sel_b.id WHERE sel_a.category = 5"
    );
    double time_medium = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(50, result->result_set->row_count);
    printf("    Result: 50 rows in %.2f ms\n", time_medium);
    execute_result_free(result);

    // Low selectivity (500 matches - all data)
    printf("\n[3/4] Low selectivity (500 matches - all data)...\n");
    timer_start(&timer);
    result = execute_sql_success(
        "SELECT * FROM sel_a JOIN sel_b ON sel_a.id = sel_b.id"
    );
    double time_low = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(500, result->result_set->row_count);
    printf("    Result: 500 rows in %.2f ms\n", time_low);
    execute_result_free(result);

    // No matches
    printf("\n[4/4] No matches (0 rows)...\n");
    timer_start(&timer);
    result = execute_sql_success(
        "SELECT * FROM sel_a JOIN sel_b ON sel_a.id = sel_b.id WHERE sel_a.id = 9999"
    );
    double time_none = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(0, result->result_set->row_count);
    printf("    Result: 0 rows in %.2f ms\n", time_none);
    execute_result_free(result);

    // Analysis
    printf("\n--- Selectivity Analysis ---\n");
    printf("    High (1 row):       %.2f ms\n", time_high);
    printf("    Medium (50 rows):   %.2f ms\n", time_medium);
    printf("    Low (500 rows):     %.2f ms\n", time_low);
    printf("    None (0 rows):      %.2f ms\n", time_none);

    printf("\n    Key insight: Nested Loop Join scans all n×m combinations\n");
    printf("    regardless of result size. Times are similar because we scan\n");
    printf("    500×500 combinations in all cases.\n");

    // Performance assertions
    assert_performance_with_explanation(time_high, 200.0, "High selectivity",
                                       "1 match, 500×500 scan");
    assert_performance_with_explanation(time_low, 250.0, "Low selectivity",
                                       "500 matches, 500×500 scan");

    printf("\n✓ Selectivity analysis complete!\n");
}

/* ============================================================================
 * Test 4: JOIN + WHERE Performance
 * ============================================================================ */

/**
 * Measures performance of JOIN combined with WHERE filtering.
 */
void test_join_with_where_performance(void) {
    printf("\n=== Test 4: JOIN + WHERE Performance ===\n");

    printf("\n[Setup] Creating 1,000×1,000 test tables...\n");
    create_large_test_table("jw_a", 1000, 0);
    create_large_test_table("jw_b", 1000, 0);

    Timer timer;
    ExecuteResult* result;

    // Baseline: JOIN without WHERE
    printf("\n[1/3] Baseline: JOIN without WHERE...\n");
    timer_start(&timer);
    result = execute_sql_success(
        "SELECT * FROM jw_a JOIN jw_b ON jw_a.id = jw_b.id"
    );
    double time_baseline = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(1000, result->result_set->row_count);
    printf("    Result: 1,000 rows in %.2f ms\n", time_baseline);
    execute_result_free(result);

    // JOIN + WHERE 50% filter
    printf("\n[2/3] JOIN + WHERE 50%% filter...\n");
    timer_start(&timer);
    result = execute_sql_success(
        "SELECT * FROM jw_a JOIN jw_b ON jw_a.id = jw_b.id WHERE jw_a.value <= 5000"
    );
    double time_50pct = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(500, result->result_set->row_count);
    printf("    Result: 500 rows in %.2f ms\n", time_50pct);
    execute_result_free(result);

    // JOIN + WHERE highly selective
    printf("\n[3/3] JOIN + WHERE highly selective (1%% of data)...\n");
    timer_start(&timer);
    result = execute_sql_success(
        "SELECT * FROM jw_a JOIN jw_b ON jw_a.id = jw_b.id WHERE jw_a.id < 10"
    );
    double time_selective = timer_end_ms(&timer);

    TEST_ASSERT_EQUAL(9, result->result_set->row_count);
    printf("    Result: 9 rows in %.2f ms\n", time_selective);
    execute_result_free(result);

    // Analysis
    printf("\n--- JOIN + WHERE Analysis ---\n");
    printf("    Baseline (no WHERE):  %.2f ms (1,000 rows)\n", time_baseline);
    printf("    50%% filter:           %.2f ms (500 rows)\n", time_50pct);
    printf("    Highly selective:     %.2f ms (9 rows)\n", time_selective);

    double overhead_50pct = time_50pct - time_baseline;
    double overhead_selective = time_selective - time_baseline;

    printf("\n    WHERE overhead:\n");
    printf("      50%% filter:     %.2f ms\n", overhead_50pct);
    printf("      Selective:      %.2f ms\n", overhead_selective);

    printf("\n    Key insight: WHERE is O(n) post-filter. JOIN O(n×m) cost dominates.\n");

    // Performance assertions
    assert_performance_with_explanation(time_baseline, 600.0, "JOIN baseline",
                                       "1K×1K without WHERE");
    assert_performance_with_explanation(time_50pct, 650.0, "JOIN + WHERE 50%",
                                       "Minimal filter overhead");

    printf("\n✓ JOIN + WHERE analysis complete!\n");
}

/* ============================================================================
 * Main Test Runner
 * ============================================================================ */

int main(void) {
    UNITY_BEGIN();

    printf("\n");
    printf("========================================\n");
    printf("  JOIN PERFORMANCE BASELINE TESTS\n");
    printf("  Phase 4.11\n");
    printf("========================================\n");
    printf("\n");
    printf("Purpose: Establish performance baselines for Phase 5 INDEX optimization.\n");
    printf("\n");
    printf("Tests:\n");
    printf("  1. Nested Loop Complexity Verification (O(n×m))\n");
    printf("  2. Baseline Performance Measurement\n");
    printf("  3. Varying Selectivity Performance\n");
    printf("  4. JOIN + WHERE Performance\n");
    printf("\n");

    RUN_TEST(test_nested_loop_complexity_verification);
    RUN_TEST(test_join_performance_baseline);
    RUN_TEST(test_join_performance_varying_selectivity);
    RUN_TEST(test_join_with_where_performance);

    printf("\n");
    printf("========================================\n");
    printf("  ALL BASELINE TESTS COMPLETE\n");
    printf("========================================\n");
    printf("\n");

    return UNITY_END();
}
