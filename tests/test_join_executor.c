#define _POSIX_C_SOURCE 200809L
#include "unity/unity.h"
#include "join_executor.h"
#include "catalog.h"
#include "pager.h"
#include "executor.h"
#include "parser.h"
#include "schema.h"
#include "row.h"
#include "btree.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static Catalog* catalog = NULL;
static Pager* pager = NULL;
static const char* test_db_file = "test_join.db";

void setUp(void) {
    // 테스트 DB 파일 삭제
    unlink(test_db_file);

    // Pager 및 Catalog 초기화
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

/**
 * 테스트용 테이블 생성 및 데이터 삽입 헬퍼
 */
static void create_test_users_table(int row_count) {
    // CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT)
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 2);
    TEST_ASSERT_NOT_NULL(schema);

    Status status = catalog_create_table(catalog, schema);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // 데이터 삽입
    if (row_count > 0) {
        TableEntry* entry = catalog_find_table(catalog, "users");
        TEST_ASSERT_NOT_NULL(entry);

        BTree btree = {pager, entry->root_page};
        for (int i = 1; i <= row_count; i++) {
            Row* row = row_create(2);
            row_set_value(row, 0, value_create_integer(i));

            char name[32];
            snprintf(name, sizeof(name), "User%d", i);
            row_set_value(row, 1, value_create_text(name));

            u8* buffer = malloc(entry->schema->row_size);
            row_serialize(row, entry->schema, buffer);
            btree_insert(&btree, i, buffer, entry->schema->row_size);

            free(buffer);
            row_free(row);
        }
    }
}

static void create_test_orders_table(int row_count) {
    // CREATE TABLE orders (id INTEGER PRIMARY KEY, amount INTEGER)
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "amount", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("orders", columns, 2);
    TEST_ASSERT_NOT_NULL(schema);

    Status status = catalog_create_table(catalog, schema);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // 데이터 삽입
    if (row_count > 0) {
        TableEntry* entry = catalog_find_table(catalog, "orders");
        TEST_ASSERT_NOT_NULL(entry);

        BTree btree = {pager, entry->root_page};
        for (int i = 1; i <= row_count; i++) {
            Row* row = row_create(2);
            row_set_value(row, 0, value_create_integer(i));
            row_set_value(row, 1, value_create_integer(i * 100));

            u8* buffer = malloc(entry->schema->row_size);
            row_serialize(row, entry->schema, buffer);
            btree_insert(&btree, i, buffer, entry->schema->row_size);

            free(buffer);
            row_free(row);
        }
    }
}

/**
 * Test 1: Cartesian Product (기본 기능)
 *
 * users: 2 rows × orders: 3 rows = 6 rows
 */
void test_join_cartesian_product(void) {
    // Setup
    create_test_users_table(2);   // (1, "User1"), (2, "User2")
    create_test_orders_table(3);  // (1, 100), (2, 200), (3, 300)

    // JOIN 컨텍스트 생성
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    TEST_ASSERT_NOT_NULL(users);
    TEST_ASSERT_NOT_NULL(orders);

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = NULL,  // NULL = cartesian product
        .catalog = catalog,
        .pager = pager
    };

    // JOIN 실행
    ResultSet* result = execute_nested_loop_join(&ctx);

    // 검증
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(6, result->row_count);  // 2 × 3 = 6
    TEST_ASSERT_EQUAL(4, result->column_count);  // 2 + 2 = 4 columns

    // 컬럼명 검증 (table.column 형식)
    TEST_ASSERT_EQUAL_STRING("users.id", result->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("users.name", result->column_names[1]);
    TEST_ASSERT_EQUAL_STRING("orders.id", result->column_names[2]);
    TEST_ASSERT_EQUAL_STRING("orders.amount", result->column_names[3]);

    // 첫 번째 row 검증: (1, "User1", 1, 100)
    TEST_ASSERT_EQUAL(TYPE_INTEGER, result->rows[0][0]->type);
    TEST_ASSERT_EQUAL(1, result->rows[0][0]->data.integer_value);
    TEST_ASSERT_EQUAL(TYPE_TEXT, result->rows[0][1]->type);
    TEST_ASSERT_EQUAL_STRING("User1", result->rows[0][1]->data.text_value);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, result->rows[0][2]->type);
    TEST_ASSERT_EQUAL(1, result->rows[0][2]->data.integer_value);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, result->rows[0][3]->type);
    TEST_ASSERT_EQUAL(100, result->rows[0][3]->data.integer_value);

    // 마지막 row 검증: (2, "User2", 3, 300)
    TEST_ASSERT_EQUAL(2, result->rows[5][0]->data.integer_value);
    TEST_ASSERT_EQUAL_STRING("User2", result->rows[5][1]->data.text_value);
    TEST_ASSERT_EQUAL(3, result->rows[5][2]->data.integer_value);
    TEST_ASSERT_EQUAL(300, result->rows[5][3]->data.integer_value);

    result_set_free(result);
}

/**
 * Test 2: Empty Left Table
 *
 * users: 0 rows × orders: 3 rows = 0 rows
 */
void test_join_empty_left_table(void) {
    create_test_users_table(0);   // Empty
    create_test_orders_table(3);  // 3 rows

    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = NULL,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(0, result->row_count);  // 0 × 3 = 0
    TEST_ASSERT_EQUAL(4, result->column_count);  // 컬럼 정의는 존재

    result_set_free(result);
}

/**
 * Test 3: Empty Right Table
 *
 * users: 2 rows × orders: 0 rows = 0 rows
 */
void test_join_empty_right_table(void) {
    create_test_users_table(2);   // 2 rows
    create_test_orders_table(0);  // Empty

    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = NULL,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(0, result->row_count);  // 2 × 0 = 0
    TEST_ASSERT_EQUAL(4, result->column_count);

    result_set_free(result);
}

/**
 * Test 4: Both Tables Empty
 *
 * users: 0 rows × orders: 0 rows = 0 rows
 */
void test_join_both_empty(void) {
    create_test_users_table(0);   // Empty
    create_test_orders_table(0);  // Empty

    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = NULL,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(0, result->row_count);  // 0 × 0 = 0
    TEST_ASSERT_EQUAL(4, result->column_count);

    result_set_free(result);
}

/**
 * Test 5: Row Structure Verification
 *
 * 1×1 JOIN으로 row 구조 상세 검증
 */
void test_join_row_structure(void) {
    create_test_users_table(1);   // (1, "User1")
    create_test_orders_table(1);  // (1, 100)

    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = NULL,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(1, result->row_count);
    TEST_ASSERT_EQUAL(4, result->column_count);

    // 모든 값 타입 및 데이터 검증
    Value** row = result->rows[0];

    // users.id = 1
    TEST_ASSERT_EQUAL(TYPE_INTEGER, row[0]->type);
    TEST_ASSERT_EQUAL(1, row[0]->data.integer_value);

    // users.name = "User1"
    TEST_ASSERT_EQUAL(TYPE_TEXT, row[1]->type);
    TEST_ASSERT_EQUAL_STRING("User1", row[1]->data.text_value);

    // orders.id = 1
    TEST_ASSERT_EQUAL(TYPE_INTEGER, row[2]->type);
    TEST_ASSERT_EQUAL(1, row[2]->data.integer_value);

    // orders.amount = 100
    TEST_ASSERT_EQUAL(TYPE_INTEGER, row[3]->type);
    TEST_ASSERT_EQUAL(100, row[3]->data.integer_value);

    result_set_free(result);
}

/**
 * Test 6: Memory Cleanup
 *
 * Valgrind로 메모리 누수 검증
 * (실제 누수 검증은 Valgrind 실행 시)
 */
void test_join_memory_cleanup(void) {
    create_test_users_table(5);
    create_test_orders_table(5);

    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = NULL,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(25, result->row_count);  // 5 × 5 = 25

    // ResultSet 해제 - 모든 내부 메모리도 해제되어야 함
    result_set_free(result);

    // 추가 실행으로 커서 재사용 검증
    result = execute_nested_loop_join(&ctx);
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(25, result->row_count);
    result_set_free(result);
}

/**
 * Test 7: End-to-End Integration with Executor
 *
 * Parser -> Executor -> JOIN Executor 전체 흐름 검증
 */
void test_select_with_join_integration(void) {
    create_test_users_table(2);
    create_test_orders_table(2);

    // Parser로 SELECT 문 파싱
    const char* sql = "SELECT * FROM users INNER JOIN orders ON users.id = orders.id";
    Parser* parser;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);

    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);
    TEST_ASSERT_NOT_NULL(ast->select.join_clause);

    // Executor로 실행
    Executor* executor = executor_init(catalog, pager);
    ExecuteResult* exec_result = executor_execute(executor, ast);

    TEST_ASSERT_NOT_NULL(exec_result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, exec_result->status);
    TEST_ASSERT_NOT_NULL(exec_result->result_set);

    // P4.5 stub는 모든 조건을 true로 평가 -> cartesian product
    // 2 × 2 = 4 rows
    TEST_ASSERT_EQUAL(4, exec_result->result_set->row_count);
    TEST_ASSERT_EQUAL(4, exec_result->result_set->column_count);

    // Cleanup
    execute_result_free(exec_result);
    executor_free(executor);
    ast_free(ast);
    parser_free(parser);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_join_cartesian_product);
    RUN_TEST(test_join_empty_left_table);
    RUN_TEST(test_join_empty_right_table);
    RUN_TEST(test_join_both_empty);
    RUN_TEST(test_join_row_structure);
    RUN_TEST(test_join_memory_cleanup);
    RUN_TEST(test_select_with_join_integration);

    return UNITY_END();
}
