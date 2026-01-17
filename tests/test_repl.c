#define _POSIX_C_SOURCE 200809L
#include "unity.h"
#include "../include/repl.h"
#include "../include/executor.h"
#include "../include/row.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Test file for REPL Result Formatting (P2.20)
 *
 * Tests the format_result() function which formats ResultSet
 * as a table with headers, separators, and row counts.
 */

/* ============================================================
 * Test Setup and Teardown
 * ============================================================ */

void setUp(void) {
    // Called before each test
}

void tearDown(void) {
    // Called after each test
}

/* ============================================================
 * Helper Functions
 * ============================================================ */

/**
 * Read file contents into a dynamically allocated string.
 * Caller must free the returned string.
 */
static char* read_file_contents(FILE* fp) {
    if (!fp) return NULL;

    // Get file size
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    // Allocate buffer
    char* buffer = malloc(size + 1);
    if (!buffer) return NULL;

    // Read contents
    size_t read = fread(buffer, 1, size, fp);
    buffer[read] = '\0';

    return buffer;
}

/**
 * Create a simple ResultSet for testing.
 */
static ResultSet* create_test_result_set(void) {
    const char* columns[] = {"id", "name"};
    ResultSet* rs = result_set_create(columns, 2);

    // Add row 1: (1, "Alice")
    Value row1[2];
    row1[0].type = TYPE_INTEGER;
    row1[0].data.integer_value = 1;
    row1[1].type = TYPE_TEXT;
    row1[1].data.text_value = strdup("Alice");
    result_set_add_row(rs, row1);
    free(row1[1].data.text_value);

    // Add row 2: (2, "Bob")
    Value row2[2];
    row2[0].type = TYPE_INTEGER;
    row2[0].data.integer_value = 2;
    row2[1].type = TYPE_TEXT;
    row2[1].data.text_value = strdup("Bob");
    result_set_add_row(rs, row2);
    free(row2[1].data.text_value);

    return rs;
}

/**
 * Create an empty ResultSet for testing.
 */
static ResultSet* create_empty_result_set(void) {
    const char* columns[] = {"id", "name"};
    ResultSet* rs = result_set_create(columns, 2);
    return rs;
}

/* ============================================================
 * Test Cases
 * ============================================================ */

/**
 * Test: format_result with basic data
 * Should display table with headers, data, and row count
 */
void test_format_result_basic_table(void) {
    ResultSet* rs = create_test_result_set();
    TEST_ASSERT_NOT_NULL(rs);

    // Format to temporary file
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    format_result(rs, fp);

    // Read formatted output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);

    // Verify output contains expected elements
    TEST_ASSERT_NOT_NULL(strstr(output, "id"));      // Column header
    TEST_ASSERT_NOT_NULL(strstr(output, "name"));    // Column header
    TEST_ASSERT_NOT_NULL(strstr(output, "Alice"));   // Data row
    TEST_ASSERT_NOT_NULL(strstr(output, "Bob"));     // Data row
    TEST_ASSERT_NOT_NULL(strstr(output, "2 rows"));  // Row count
    TEST_ASSERT_NOT_NULL(strstr(output, "+"));       // Border
    TEST_ASSERT_NOT_NULL(strstr(output, "-"));       // Separator
    TEST_ASSERT_NOT_NULL(strstr(output, "|"));       // Column separator

    // Cleanup
    free(output);
    fclose(fp);
    result_set_free(rs);
}

/**
 * Test: format_result with empty result set
 * Should handle empty result gracefully
 */
void test_format_result_empty_table(void) {
    ResultSet* rs = create_empty_result_set();
    TEST_ASSERT_NOT_NULL(rs);

    // Format to temporary file
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    format_result(rs, fp);

    // Read formatted output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);

    // For empty result, should show headers and "0 rows"
    TEST_ASSERT_NOT_NULL(strstr(output, "id"));      // Column header
    TEST_ASSERT_NOT_NULL(strstr(output, "name"));    // Column header
    TEST_ASSERT_NOT_NULL(strstr(output, "0 rows"));  // Row count

    // Cleanup
    free(output);
    fclose(fp);
    result_set_free(rs);
}

/**
 * Test: format_result with varying column widths
 * Should calculate column widths based on content
 */
void test_format_result_column_width_calculation(void) {
    const char* columns[] = {"id", "description"};
    ResultSet* rs = result_set_create(columns, 2);

    // Add row with long text
    Value row1[2];
    row1[0].type = TYPE_INTEGER;
    row1[0].data.integer_value = 1;
    row1[1].type = TYPE_TEXT;
    row1[1].data.text_value = strdup("This is a very long description");
    result_set_add_row(rs, row1);
    free(row1[1].data.text_value);

    // Format to temporary file
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    format_result(rs, fp);

    // Read formatted output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);

    // Verify long text is present and properly formatted
    TEST_ASSERT_NOT_NULL(strstr(output, "This is a very long description"));
    TEST_ASSERT_NOT_NULL(strstr(output, "1 row"));  // Singular "row"

    // Cleanup
    free(output);
    fclose(fp);
    result_set_free(rs);
}

/**
 * Test: format_result with large integers
 * Should handle large integer values correctly
 */
void test_format_result_large_integers(void) {
    const char* columns[] = {"bignum"};
    ResultSet* rs = result_set_create(columns, 1);

    // Add row with large integer
    Value row1[1];
    row1[0].type = TYPE_INTEGER;
    row1[0].data.integer_value = 9223372036854775807LL;  // LLONG_MAX
    result_set_add_row(rs, row1);

    // Format to temporary file
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    format_result(rs, fp);

    // Read formatted output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);

    // Verify large number is present
    TEST_ASSERT_NOT_NULL(strstr(output, "9223372036854775807"));

    // Cleanup
    free(output);
    fclose(fp);
    result_set_free(rs);
}

/**
 * Test: format_result with NULL values
 * Should handle NULL text values gracefully
 */
void test_format_result_null_values(void) {
    const char* columns[] = {"id", "nullable"};
    ResultSet* rs = result_set_create(columns, 2);

    // Add row with NULL text
    Value row1[2];
    row1[0].type = TYPE_INTEGER;
    row1[0].data.integer_value = 1;
    row1[1].type = TYPE_TEXT;
    row1[1].data.text_value = NULL;  // NULL value
    result_set_add_row(rs, row1);

    // Format to temporary file
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    format_result(rs, fp);

    // Read formatted output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);

    // Verify NULL is displayed
    TEST_ASSERT_NOT_NULL(strstr(output, "NULL"));

    // Cleanup
    free(output);
    fclose(fp);
    result_set_free(rs);
}

/**
 * Test: format_result with single row
 * Should display "1 row" (singular) not "1 rows"
 */
void test_format_result_singular_row_count(void) {
    const char* columns[] = {"id"};
    ResultSet* rs = result_set_create(columns, 1);

    // Add single row
    Value row1[1];
    row1[0].type = TYPE_INTEGER;
    row1[0].data.integer_value = 42;
    result_set_add_row(rs, row1);

    // Format to temporary file
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    format_result(rs, fp);

    // Read formatted output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);

    // Verify singular form
    TEST_ASSERT_NOT_NULL(strstr(output, "1 row"));
    TEST_ASSERT_NULL(strstr(output, "1 rows"));  // Should NOT say "1 rows"

    // Cleanup
    free(output);
    fclose(fp);
    result_set_free(rs);
}

/* ============================================================
 * Test Runner
 * ============================================================ */

int main(void) {
    UNITY_BEGIN();

    // Basic formatting tests
    RUN_TEST(test_format_result_basic_table);
    RUN_TEST(test_format_result_empty_table);

    // Column width tests
    RUN_TEST(test_format_result_column_width_calculation);

    // Data type tests
    RUN_TEST(test_format_result_large_integers);
    RUN_TEST(test_format_result_null_values);

    // Edge case tests
    RUN_TEST(test_format_result_singular_row_count);

    return UNITY_END();
}
