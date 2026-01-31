#include "../include/executor.h"
#include "../include/parser.h"
#include "../include/catalog.h"
#include "unity/unity.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char* TEST_DB_FILE = "test_index_ddl.db";
static Pager* pager = NULL;
static Catalog* catalog = NULL;
static Executor* executor = NULL;

void setUp(void) {
    unlink(TEST_DB_FILE);
    pager_open(TEST_DB_FILE, &pager);
    catalog = catalog_init(pager);
    executor = executor_init(catalog, pager);

    // Create test table
    const char* create_table_sql =
        "CREATE TABLE users (id INTEGER PRIMARY KEY, age INTEGER, name TEXT);";
    Parser* parser = NULL;
    parser_init(create_table_sql, &parser);
    ASTNode* ast = parser_parse(parser);
    ExecuteResult* result = executor_execute(executor, ast);
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

void tearDown(void) {
    executor_free(executor);
    executor = NULL;
    catalog_free(catalog);
    catalog = NULL;
    if (pager) {
        pager_close(pager);
        pager = NULL;
    }
    unlink(TEST_DB_FILE);
}

/* Test 1: Basic CREATE INDEX */
void test_create_index_basic(void) {
    const char* sql = "CREATE INDEX idx_age ON users(age);";

    Parser* parser = NULL;
    parser_init(sql, &parser);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_CREATE_INDEX, ast->type);

    CreateIndexNode* node = (CreateIndexNode*)ast;
    TEST_ASSERT_EQUAL_STRING("idx_age", node->index_name);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);
    TEST_ASSERT_EQUAL_STRING("age", node->column_name);
    TEST_ASSERT_FALSE(node->is_unique);

    // Execute
    ExecuteResult* result = executor_execute(executor, ast);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);

    // Verify index created
    IndexEntry* index = catalog_find_index(catalog, "idx_age");
    TEST_ASSERT_NOT_NULL(index);
    TEST_ASSERT_EQUAL_STRING("users", index->table_name);
    TEST_ASSERT_EQUAL_STRING("age", index->column_name);

    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

/* Test 2: CREATE UNIQUE INDEX */
void test_create_unique_index(void) {
    const char* sql = "CREATE UNIQUE INDEX idx_email ON users(name);";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    CreateIndexNode* node = (CreateIndexNode*)ast;
    TEST_ASSERT_TRUE(node->is_unique);

    ExecuteResult* result = executor_execute(executor, ast);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);

    IndexEntry* index = catalog_find_index(catalog, "idx_email");
    TEST_ASSERT_NOT_NULL(index);
    TEST_ASSERT_TRUE(index->is_unique);

    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

/* Test 3: CREATE INDEX on nonexistent table */
void test_create_index_nonexistent_table(void) {
    const char* sql = "CREATE INDEX idx_test ON nonexistent(col);";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    ExecuteResult* result = executor_execute(executor, ast);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);
    TEST_ASSERT_NOT_NULL(strstr(result->message, "does not exist"));

    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

/* Test 4: CREATE INDEX on nonexistent column */
void test_create_index_nonexistent_column(void) {
    const char* sql = "CREATE INDEX idx_test ON users(nonexistent);";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    ExecuteResult* result = executor_execute(executor, ast);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);
    TEST_ASSERT_NOT_NULL(strstr(result->message, "does not exist"));

    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

/* Test 5: Duplicate index name */
void test_create_index_duplicate_name(void) {
    // Create first index
    const char* sql1 = "CREATE INDEX idx_age ON users(age);";
    Parser* parser1 = NULL;
    parser_init(sql1, &parser1);
    ASTNode* ast1 = parser_parse(parser1);
    ExecuteResult* result1 = executor_execute(executor, ast1);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result1->status);
    execute_result_free(result1);
    ast_free(ast1);
    parser_free(parser1);

    // Try to create second index with same name
    const char* sql2 = "CREATE INDEX idx_age ON users(name);";
    Parser* parser2 = NULL;
    parser_init(sql2, &parser2);
    ASTNode* ast2 = parser_parse(parser2);
    ExecuteResult* result2 = executor_execute(executor, ast2);

    TEST_ASSERT_EQUAL(STATUS_ERROR, result2->status);
    TEST_ASSERT_NOT_NULL(strstr(result2->message, "already exists"));

    execute_result_free(result2);
    ast_free(ast2);
    parser_free(parser2);
}

/* Test 6: DROP INDEX basic */
void test_drop_index_basic(void) {
    // Create index first
    const char* create_sql = "CREATE INDEX idx_age ON users(age);";
    Parser* parser1 = NULL;
    parser_init(create_sql, &parser1);
    ASTNode* ast1 = parser_parse(parser1);
    ExecuteResult* result1 = executor_execute(executor, ast1);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result1->status);
    execute_result_free(result1);
    ast_free(ast1);
    parser_free(parser1);

    // Drop index
    const char* drop_sql = "DROP INDEX idx_age;";
    Parser* parser2 = NULL;
    parser_init(drop_sql, &parser2);
    ASTNode* ast2 = parser_parse(parser2);

    TEST_ASSERT_NOT_NULL(ast2);
    TEST_ASSERT_EQUAL(AST_DROP_INDEX, ast2->type);

    DropIndexNode* node = (DropIndexNode*)ast2;
    TEST_ASSERT_EQUAL_STRING("idx_age", node->index_name);

    ExecuteResult* result2 = executor_execute(executor, ast2);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result2->status);

    // Verify index dropped
    IndexEntry* index = catalog_find_index(catalog, "idx_age");
    TEST_ASSERT_NULL(index);

    execute_result_free(result2);
    ast_free(ast2);
    parser_free(parser2);
}

/* Test 7: DROP nonexistent index */
void test_drop_index_nonexistent(void) {
    const char* sql = "DROP INDEX nonexistent;";

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    ExecuteResult* result = executor_execute(executor, ast);
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);
    TEST_ASSERT_NOT_NULL(strstr(result->message, "does not exist"));

    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);
}

/* Test 8: Multiple indexes on same table */
void test_multiple_indexes_on_table(void) {
    const char* sql1 = "CREATE INDEX idx_age ON users(age);";
    const char* sql2 = "CREATE INDEX idx_name ON users(name);";

    // Create first index
    Parser* parser1 = NULL;
    parser_init(sql1, &parser1);
    ASTNode* ast1 = parser_parse(parser1);
    ExecuteResult* result1 = executor_execute(executor, ast1);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result1->status);
    execute_result_free(result1);
    ast_free(ast1);
    parser_free(parser1);

    // Create second index
    Parser* parser2 = NULL;
    parser_init(sql2, &parser2);
    ASTNode* ast2 = parser_parse(parser2);
    ExecuteResult* result2 = executor_execute(executor, ast2);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result2->status);
    execute_result_free(result2);
    ast_free(ast2);
    parser_free(parser2);

    // Verify both exist
    TEST_ASSERT_NOT_NULL(catalog_find_index(catalog, "idx_age"));
    TEST_ASSERT_NOT_NULL(catalog_find_index(catalog, "idx_name"));
    TEST_ASSERT_EQUAL(2, catalog->index_count);
}

/* Test 9: Index persistence across restart */
void test_index_persistence(void) {
    // Create index
    const char* sql = "CREATE INDEX idx_age ON users(age);";
    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);
    ExecuteResult* result = executor_execute(executor, ast);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);

    // Verify created
    TEST_ASSERT_NOT_NULL(catalog_find_index(catalog, "idx_age"));

    // Restart (free and reload)
    executor_free(executor);
    catalog_free(catalog);
    catalog = catalog_init(pager);
    executor = executor_init(catalog, pager);

    // Verify persistence
    IndexEntry* index = catalog_find_index(catalog, "idx_age");
    TEST_ASSERT_NOT_NULL(index);
    TEST_ASSERT_EQUAL_STRING("users", index->table_name);
    TEST_ASSERT_EQUAL_STRING("age", index->column_name);
}

/* Test 10: Parse error handling */
void test_parse_error_missing_on(void) {
    const char* sql = "CREATE INDEX idx_age users(age);";  // Missing ON

    Parser* parser = NULL;
    parser_init(sql, &parser);
    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NULL(ast);  // Parse should fail

    parser_free(parser);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_create_index_basic);
    RUN_TEST(test_create_unique_index);
    RUN_TEST(test_create_index_nonexistent_table);
    RUN_TEST(test_create_index_nonexistent_column);
    RUN_TEST(test_create_index_duplicate_name);
    RUN_TEST(test_drop_index_basic);
    RUN_TEST(test_drop_index_nonexistent);
    RUN_TEST(test_multiple_indexes_on_table);
    RUN_TEST(test_index_persistence);
    RUN_TEST(test_parse_error_missing_on);

    return UNITY_END();
}
