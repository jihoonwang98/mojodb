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
 * P4.6: Helper - Create orders table with user_id column
 * Schema: (id INTEGER PRIMARY KEY, user_id INTEGER, amount INTEGER)
 */
static void create_test_orders_with_user_ids(void) {
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "user_id", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0},
        {.name = "amount", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("orders", columns, 3);
    TEST_ASSERT_NOT_NULL(schema);

    Status status = catalog_create_table(catalog, schema);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Insert data: (1, 1, 100), (2, 1, 200), (3, 2, 150)
    TableEntry* entry = catalog_find_table(catalog, "orders");
    TEST_ASSERT_NOT_NULL(entry);

    BTree btree = {pager, entry->root_page};

    // Order 1: user_id=1, amount=100
    Row* row1 = row_create(3);
    row_set_value(row1, 0, value_create_integer(1));
    row_set_value(row1, 1, value_create_integer(1));
    row_set_value(row1, 2, value_create_integer(100));
    u8* buffer1 = malloc(entry->schema->row_size);
    row_serialize(row1, entry->schema, buffer1);
    btree_insert(&btree, 1, buffer1, entry->schema->row_size);
    free(buffer1);
    row_free(row1);

    // Order 2: user_id=1, amount=200
    Row* row2 = row_create(3);
    row_set_value(row2, 0, value_create_integer(2));
    row_set_value(row2, 1, value_create_integer(1));
    row_set_value(row2, 2, value_create_integer(200));
    u8* buffer2 = malloc(entry->schema->row_size);
    row_serialize(row2, entry->schema, buffer2);
    btree_insert(&btree, 2, buffer2, entry->schema->row_size);
    free(buffer2);
    row_free(row2);

    // Order 3: user_id=2, amount=150
    Row* row3 = row_create(3);
    row_set_value(row3, 0, value_create_integer(3));
    row_set_value(row3, 1, value_create_integer(2));
    row_set_value(row3, 2, value_create_integer(150));
    u8* buffer3 = malloc(entry->schema->row_size);
    row_serialize(row3, entry->schema, buffer3);
    btree_insert(&btree, 3, buffer3, entry->schema->row_size);
    free(buffer3);
    row_free(row3);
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
 * P4.6: 실제 ON 조건 평가 (users.id = orders.id)
 */
void test_select_with_join_integration(void) {
    create_test_users_table(2);   // (1, "User1"), (2, "User2")
    create_test_orders_table(2);  // (1, 100), (2, 200)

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

    // P4.6: 실제 JOIN 조건 평가 (users.id = orders.id)
    // Expected: (1, User1, 1, 100), (2, User2, 2, 200) = 2 rows
    TEST_ASSERT_EQUAL(2, exec_result->result_set->row_count);
    TEST_ASSERT_EQUAL(4, exec_result->result_set->column_count);

    // Verify matched rows
    ResultSet* result = exec_result->result_set;

    // Row 1: user 1 + order 1
    TEST_ASSERT_EQUAL(1, result->rows[0][0]->data.integer_value);  // users.id
    TEST_ASSERT_EQUAL_STRING("User1", result->rows[0][1]->data.text_value);  // users.name
    TEST_ASSERT_EQUAL(1, result->rows[0][2]->data.integer_value);  // orders.id
    TEST_ASSERT_EQUAL(100, result->rows[0][3]->data.integer_value);  // orders.amount

    // Row 2: user 2 + order 2
    TEST_ASSERT_EQUAL(2, result->rows[1][0]->data.integer_value);  // users.id
    TEST_ASSERT_EQUAL_STRING("User2", result->rows[1][1]->data.text_value);  // users.name
    TEST_ASSERT_EQUAL(2, result->rows[1][2]->data.integer_value);  // orders.id
    TEST_ASSERT_EQUAL(200, result->rows[1][3]->data.integer_value);  // orders.amount

    // Cleanup
    execute_result_free(exec_result);
    executor_free(executor);
    ast_free(ast);
    parser_free(parser);
}

/**
 * P4.6 Test 8: Qualified Identifier Basic Test
 *
 * Test: users.id = orders.user_id
 * users: (1, "User1"), (2, "User2")
 * orders: (1, 1, 100), (2, 1, 200), (3, 2, 150)
 * Expected: 3 matches (user 1 → orders 1,2; user 2 → order 3)
 */
void test_join_on_qualified_identifier_basic(void) {
    // Setup
    create_test_users_table(2);
    create_test_orders_with_user_ids();

    // Parse: SELECT * FROM users JOIN orders ON users.id = orders.user_id
    Parser* parser;
    Status status = parser_init("SELECT * FROM users JOIN orders ON users.id = orders.user_id", &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);
    TEST_ASSERT_NOT_NULL(ast->select.join_clause);

    // Execute JOIN
    SelectNode* select = &ast->select;
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    TEST_ASSERT_NOT_NULL(users);
    TEST_ASSERT_NOT_NULL(orders);

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = select->join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    // Verify: 3 matches
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(3, result->row_count);
    TEST_ASSERT_EQUAL(5, result->column_count);  // users(id, name) + orders(id, user_id, amount)

    // First row: user 1 + order 1 (user_id=1)
    TEST_ASSERT_EQUAL(1, result->rows[0][0]->data.integer_value);  // users.id
    TEST_ASSERT_EQUAL_STRING("User1", result->rows[0][1]->data.text_value);  // users.name
    TEST_ASSERT_EQUAL(1, result->rows[0][2]->data.integer_value);  // orders.id
    TEST_ASSERT_EQUAL(1, result->rows[0][3]->data.integer_value);  // orders.user_id
    TEST_ASSERT_EQUAL(100, result->rows[0][4]->data.integer_value);  // orders.amount

    // Second row: user 1 + order 2 (user_id=1)
    TEST_ASSERT_EQUAL(1, result->rows[1][0]->data.integer_value);  // users.id
    TEST_ASSERT_EQUAL(1, result->rows[1][3]->data.integer_value);  // orders.user_id
    TEST_ASSERT_EQUAL(200, result->rows[1][4]->data.integer_value);  // orders.amount

    // Third row: user 2 + order 3 (user_id=2)
    TEST_ASSERT_EQUAL(2, result->rows[2][0]->data.integer_value);  // users.id
    TEST_ASSERT_EQUAL_STRING("User2", result->rows[2][1]->data.text_value);  // users.name
    TEST_ASSERT_EQUAL(3, result->rows[2][2]->data.integer_value);  // orders.id
    TEST_ASSERT_EQUAL(2, result->rows[2][3]->data.integer_value);  // orders.user_id
    TEST_ASSERT_EQUAL(150, result->rows[2][4]->data.integer_value);  // orders.amount

    result_set_free(result);
    ast_free(ast);
    parser_free(parser);
}

/**
 * P4.6 Test 9: Unqualified Identifier Test
 *
 * Test: id = user_id (without table names)
 * Left precedence: 'id' should resolve to users.id first
 */
void test_join_on_unqualified_identifier(void) {
    create_test_users_table(2);
    create_test_orders_with_user_ids();

    // Parse with unqualified columns
    Parser* parser;
    Status status = parser_init("SELECT * FROM users JOIN orders ON id = user_id", &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    SelectNode* select = &ast->select;
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = select->join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    // Should match same as qualified version
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(3, result->row_count);

    result_set_free(result);
    ast_free(ast);
    parser_free(parser);
}

/**
 * P4.6 Test 10: Comparison Operators Test
 *
 * Test: amount > 150 (inequality operator)
 */
void test_join_on_comparison_operators(void) {
    create_test_users_table(2);
    create_test_orders_with_user_ids();

    // Test: orders.amount > 150
    // Expected: orders 2 (amount=200) matches all users = 2 rows
    Parser* parser;
    Status status = parser_init("SELECT * FROM users JOIN orders ON orders.amount > 150", &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    SelectNode* select = &ast->select;
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = select->join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    // Only order 2 (amount=200 > 150) should match
    // 2 users × 1 order = 2 rows
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(2, result->row_count);
    TEST_ASSERT_EQUAL(200, result->rows[0][4]->data.integer_value);  // amount
    TEST_ASSERT_EQUAL(200, result->rows[1][4]->data.integer_value);

    result_set_free(result);
    ast_free(ast);
    parser_free(parser);
}

/**
 * P4.6 Test 11: AND Logical Operator Test
 *
 * Test: users.id = orders.user_id AND orders.amount > 150
 */
void test_join_on_and_condition(void) {
    create_test_users_table(2);
    create_test_orders_with_user_ids();

    Parser* parser;
    Status status = parser_init("SELECT * FROM users JOIN orders ON users.id = orders.user_id AND orders.amount > 150", &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    SelectNode* select = &ast->select;
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = select->join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    // Only matches where BOTH conditions are true:
    // - user 1, order 2 (user_id=1 AND amount=200 > 150) ✓
    // Expected: 1 row
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(1, result->row_count);
    TEST_ASSERT_EQUAL(1, result->rows[0][0]->data.integer_value);  // users.id = 1
    TEST_ASSERT_EQUAL(2, result->rows[0][2]->data.integer_value);  // orders.id = 2
    TEST_ASSERT_EQUAL(200, result->rows[0][4]->data.integer_value);  // amount = 200

    result_set_free(result);
    ast_free(ast);
    parser_free(parser);
}

/**
 * P4.6 Test 12: OR Logical Operator Test
 *
 * Test: users.id = 1 OR orders.user_id = 2
 */
void test_join_on_or_condition(void) {
    create_test_users_table(2);
    create_test_orders_with_user_ids();

    Parser* parser;
    Status status = parser_init("SELECT * FROM users JOIN orders ON users.id = 1 OR orders.user_id = 2", &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    SelectNode* select = &ast->select;
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = select->join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    // Matches:
    // - user 1 × all orders (users.id = 1 is true) = 3 rows
    // - user 2 × order 3 (user_id = 2) = 1 row
    // Total: 4 rows (but user 2 + order 3 is double-counted)
    // Actually: user 1 × 3 orders + user 2 × 1 order = 4 rows
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(4, result->row_count);

    result_set_free(result);
    ast_free(ast);
    parser_free(parser);
}

/**
 * P4.6 Test 13: No Matches (condition never satisfied)
 */
void test_join_on_no_matches(void) {
    create_test_users_table(2);
    create_test_orders_with_user_ids();

    // Condition that's never true: users.id = 999
    Parser* parser;
    Status status = parser_init("SELECT * FROM users JOIN orders ON users.id = 999", &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    SelectNode* select = &ast->select;
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = select->join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    // No matches = empty result
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(0, result->row_count);

    result_set_free(result);
    ast_free(ast);
    parser_free(parser);
}

/**
 * P4.6 Test 14: Type Mismatch (INTEGER vs TEXT)
 */
void test_join_on_type_mismatch(void) {
    create_test_users_table(2);
    create_test_orders_with_user_ids();

    // Type mismatch: users.name (TEXT) = orders.amount (INTEGER)
    Parser* parser;
    Status status = parser_init("SELECT * FROM users JOIN orders ON users.name = orders.amount", &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    SelectNode* select = &ast->select;
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = select->join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    // Type mismatch = no matches
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(0, result->row_count);

    result_set_free(result);
    ast_free(ast);
    parser_free(parser);
}

/**
 * P4.6 Test 15: TEXT Comparison
 */
void test_join_on_text_comparison(void) {
    create_test_users_table(2);  // User1, User2
    create_test_orders_with_user_ids();

    // Compare: users.name = "User1"
    Parser* parser;
    Status status = parser_init("SELECT * FROM users JOIN orders ON users.name = 'User1'", &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    SelectNode* select = &ast->select;
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = select->join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* result = execute_nested_loop_join(&ctx);

    // User 1 matches × 3 orders = 3 rows
    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(3, result->row_count);

    // All rows should have User1
    for (size_t i = 0; i < result->row_count; i++) {
        TEST_ASSERT_EQUAL_STRING("User1", result->rows[i][1]->data.text_value);
    }

    result_set_free(result);
    ast_free(ast);
    parser_free(parser);
}

int main(void) {
    UNITY_BEGIN();

    // P4.5 tests (cartesian product)
    RUN_TEST(test_join_cartesian_product);
    RUN_TEST(test_join_empty_left_table);
    RUN_TEST(test_join_empty_right_table);
    RUN_TEST(test_join_both_empty);
    RUN_TEST(test_join_row_structure);
    RUN_TEST(test_join_memory_cleanup);
    RUN_TEST(test_select_with_join_integration);

    // P4.6: JOIN ON condition evaluation tests
    RUN_TEST(test_join_on_qualified_identifier_basic);
    RUN_TEST(test_join_on_unqualified_identifier);
    RUN_TEST(test_join_on_comparison_operators);
    RUN_TEST(test_join_on_and_condition);
    RUN_TEST(test_join_on_or_condition);
    RUN_TEST(test_join_on_no_matches);
    RUN_TEST(test_join_on_type_mismatch);
    RUN_TEST(test_join_on_text_comparison);

    return UNITY_END();
}
