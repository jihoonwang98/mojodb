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
 * Meta Commands Test Cases
 * ============================================================ */

/**
 * Test: .tables command with empty database
 * Should show "(no tables)" message
 */
void test_meta_command_tables_empty(void) {
    // Create empty REPL
    REPL* repl = NULL;
    Status status = repl_init("test_meta_empty.db", &repl);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_NOT_NULL(repl);

    // Execute .tables command
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    status = execute_meta_command_fp(repl, ".tables", fp);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Verify output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);
    TEST_ASSERT_NOT_NULL(strstr(output, "Tables in database"));
    TEST_ASSERT_NOT_NULL(strstr(output, "(no tables)"));

    // Cleanup
    free(output);
    fclose(fp);
    repl_free(repl);
    remove("test_meta_empty.db");
}

/**
 * Test: .tables command with tables present
 * Should list all table names
 */
void test_meta_command_tables_with_data(void) {
    // Create REPL and add a table
    REPL* repl = NULL;
    Status status = repl_init("test_meta_tables.db", &repl);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Create a test table
    status = repl_execute(repl, "CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);");
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Execute .tables command
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    status = execute_meta_command_fp(repl, ".tables", fp);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Verify output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);
    TEST_ASSERT_NOT_NULL(strstr(output, "Tables in database"));
    TEST_ASSERT_NOT_NULL(strstr(output, "users"));

    // Cleanup
    free(output);
    fclose(fp);
    repl_free(repl);
    remove("test_meta_tables.db");
}

/**
 * Test: .schema command with empty database
 * Should show "(no tables)" message
 */
void test_meta_command_schema_empty(void) {
    REPL* repl = NULL;
    Status status = repl_init("test_schema_empty.db", &repl);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Execute .schema command
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    status = execute_meta_command_fp(repl, ".schema", fp);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Verify output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);
    TEST_ASSERT_NOT_NULL(strstr(output, "(no tables)"));

    // Cleanup
    free(output);
    fclose(fp);
    repl_free(repl);
    remove("test_schema_empty.db");
}

/**
 * Test: .schema command shows all table schemas
 * Should display CREATE TABLE statements for all tables
 */
void test_meta_command_schema_all(void) {
    REPL* repl = NULL;
    Status status = repl_init("test_schema_all.db", &repl);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Create test table
    status = repl_execute(repl, "CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);");
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Execute .schema command
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    status = execute_meta_command_fp(repl, ".schema", fp);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Verify output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);
    TEST_ASSERT_NOT_NULL(strstr(output, "CREATE TABLE users"));
    TEST_ASSERT_NOT_NULL(strstr(output, "id INTEGER PRIMARY KEY"));
    TEST_ASSERT_NOT_NULL(strstr(output, "name TEXT"));

    // Cleanup
    free(output);
    fclose(fp);
    repl_free(repl);
    remove("test_schema_all.db");
}

/**
 * Test: .schema [table] command for specific table
 * Should show schema for the specified table
 */
void test_meta_command_schema_specific(void) {
    REPL* repl = NULL;
    Status status = repl_init("test_schema_specific.db", &repl);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Create test tables
    status = repl_execute(repl, "CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);");
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    status = repl_execute(repl, "CREATE TABLE products (id INTEGER PRIMARY KEY);");
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Execute .schema users command
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    status = execute_meta_command_fp(repl, ".schema users", fp);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Verify output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);
    TEST_ASSERT_NOT_NULL(strstr(output, "CREATE TABLE users"));
    TEST_ASSERT_NULL(strstr(output, "products")); // Should NOT show products

    // Cleanup
    free(output);
    fclose(fp);
    repl_free(repl);
    remove("test_schema_specific.db");
}

/**
 * Test: .schema [table] for non-existent table
 * Should show error message
 */
void test_meta_command_schema_not_found(void) {
    REPL* repl = NULL;
    Status status = repl_init("test_schema_notfound.db", &repl);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Execute .schema for non-existent table
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    status = execute_meta_command_fp(repl, ".schema nonexistent", fp);
    TEST_ASSERT_EQUAL(STATUS_ERROR, status);

    // Verify error message
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);
    TEST_ASSERT_NOT_NULL(strstr(output, "Error"));
    TEST_ASSERT_NOT_NULL(strstr(output, "not found"));

    // Cleanup
    free(output);
    fclose(fp);
    repl_free(repl);
    remove("test_schema_notfound.db");
}

/**
 * Test: .exit command
 * Should set running flag to false
 */
void test_meta_command_exit(void) {
    REPL* repl = NULL;
    Status status = repl_init("test_exit.db", &repl);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_TRUE(repl->running);

    // Execute .exit command
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    status = execute_meta_command_fp(repl, ".exit", fp);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_FALSE(repl->running); // Should be false after exit

    // Verify output
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);
    TEST_ASSERT_NOT_NULL(strstr(output, "Goodbye"));

    // Cleanup
    free(output);
    fclose(fp);
    repl_free(repl);
    remove("test_exit.db");
}

/**
 * Test: .quit command (alias for .exit)
 * Should also set running flag to false
 */
void test_meta_command_quit(void) {
    REPL* repl = NULL;
    Status status = repl_init("test_quit.db", &repl);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_TRUE(repl->running);

    // Execute .quit command
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    status = execute_meta_command_fp(repl, ".quit", fp);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    TEST_ASSERT_FALSE(repl->running);

    // Cleanup
    fclose(fp);
    repl_free(repl);
    remove("test_quit.db");
}

/**
 * Test: .help command
 * Should display available meta commands
 */
void test_meta_command_help(void) {
    REPL* repl = NULL;
    Status status = repl_init("test_help.db", &repl);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Execute .help command
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    status = execute_meta_command_fp(repl, ".help", fp);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Verify output contains all commands
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);
    TEST_ASSERT_NOT_NULL(strstr(output, ".exit"));
    TEST_ASSERT_NOT_NULL(strstr(output, ".quit"));
    TEST_ASSERT_NOT_NULL(strstr(output, ".tables"));
    TEST_ASSERT_NOT_NULL(strstr(output, ".schema"));
    TEST_ASSERT_NOT_NULL(strstr(output, ".help"));

    // Cleanup
    free(output);
    fclose(fp);
    repl_free(repl);
    remove("test_help.db");
}

/**
 * Test: Unknown meta command
 * Should show error message with suggestion
 */
void test_meta_command_unknown(void) {
    REPL* repl = NULL;
    Status status = repl_init("test_unknown.db", &repl);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Execute unknown meta command
    FILE* fp = tmpfile();
    TEST_ASSERT_NOT_NULL(fp);

    status = execute_meta_command_fp(repl, ".foobar", fp);
    TEST_ASSERT_EQUAL(STATUS_ERROR, status);

    // Verify error message
    char* output = read_file_contents(fp);
    TEST_ASSERT_NOT_NULL(output);
    TEST_ASSERT_NOT_NULL(strstr(output, "Unknown meta command"));
    TEST_ASSERT_NOT_NULL(strstr(output, ".help"));

    // Cleanup
    free(output);
    fclose(fp);
    repl_free(repl);
    remove("test_unknown.db");
}

/* ============================================================
 * Test Runner
 * ============================================================ */

int main(void) {
    UNITY_BEGIN();

    // Result formatting tests
    RUN_TEST(test_format_result_basic_table);
    RUN_TEST(test_format_result_empty_table);
    RUN_TEST(test_format_result_column_width_calculation);
    RUN_TEST(test_format_result_large_integers);
    RUN_TEST(test_format_result_null_values);
    RUN_TEST(test_format_result_singular_row_count);

    // Meta commands tests
    RUN_TEST(test_meta_command_tables_empty);
    RUN_TEST(test_meta_command_tables_with_data);
    RUN_TEST(test_meta_command_schema_empty);
    RUN_TEST(test_meta_command_schema_all);
    RUN_TEST(test_meta_command_schema_specific);
    RUN_TEST(test_meta_command_schema_not_found);
    RUN_TEST(test_meta_command_exit);
    RUN_TEST(test_meta_command_quit);
    RUN_TEST(test_meta_command_help);
    RUN_TEST(test_meta_command_unknown);

    return UNITY_END();
}
