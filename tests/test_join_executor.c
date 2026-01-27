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

/* ============================================================
 * P4.7: Column Projection Test Helpers
 * ============================================================ */

/**
 * Create test joined column names array.
 * Returns: ["users.id", "users.name", "orders.id", "orders.user_id", "orders.amount"]
 */
static char** create_test_joined_column_names(size_t* out_count) {
    *out_count = 5;
    char** names = malloc(5 * sizeof(char*));

    names[0] = strdup("users.id");
    names[1] = strdup("users.name");
    names[2] = strdup("orders.id");
    names[3] = strdup("orders.user_id");
    names[4] = strdup("orders.amount");

    return names;
}

/**
 * Create test users schema (without catalog).
 * Returns schema that must be freed with schema_free().
 */
static TableSchema* create_test_users_schema_standalone(void) {
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0}
    };
    return schema_create("users", columns, 2);
}

/**
 * Create test orders schema (without catalog).
 * Returns schema that must be freed with schema_free().
 */
static TableSchema* create_test_orders_schema_standalone(void) {
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "user_id", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0},
        {.name = "amount", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };
    return schema_create("orders", columns, 3);
}

/* ============================================================
 * P4.7 Test 16: Resolve JOIN Column Index - Qualified
 * ============================================================ */

/**
 * Test: resolve_join_column_index() with qualified column names.
 *
 * Tests exact match lookup for "table.column" format.
 */
void test_resolve_join_column_index_qualified(void) {
    // Setup: joined column names
    size_t count;
    char** column_names = create_test_joined_column_names(&count);

    TableSchema* left_schema = create_test_users_schema_standalone();
    TableSchema* right_schema = create_test_orders_schema_standalone();

    // Test: Find "users.name" (should be at index 1)
    int index = resolve_join_column_index(
        "users.name",
        column_names,
        count,
        left_schema,
        right_schema
    );

    TEST_ASSERT_EQUAL(1, index);

    // Test: Find "orders.amount" (should be at index 4)
    index = resolve_join_column_index(
        "orders.amount",
        column_names,
        count,
        left_schema,
        right_schema
    );

    TEST_ASSERT_EQUAL(4, index);

    // Test: Non-existent column "users.age" (should return -1)
    index = resolve_join_column_index(
        "users.age",
        column_names,
        count,
        left_schema,
        right_schema
    );

    TEST_ASSERT_EQUAL(-1, index);

    // Cleanup
    free_column_names(column_names, count);
    schema_free(left_schema);
    schema_free(right_schema);
}

/* ============================================================
 * P4.7 Test 17: Resolve JOIN Column Index - Unqualified
 * ============================================================ */

/**
 * Test: resolve_join_column_index() with unqualified column names.
 *
 * Tests left-precedence: tries left table first, then right table.
 */
void test_resolve_join_column_index_unqualified(void) {
    // Setup
    size_t count;
    char** column_names = create_test_joined_column_names(&count);

    TableSchema* left_schema = create_test_users_schema_standalone();
    TableSchema* right_schema = create_test_orders_schema_standalone();

    // Test: "name" exists only in users (left table)
    // Should resolve to "users.name" (index 1)
    int index = resolve_join_column_index(
        "name",
        column_names,
        count,
        left_schema,
        right_schema
    );

    TEST_ASSERT_EQUAL(1, index);  // users.name

    // Test: "amount" exists only in orders (right table)
    // Should resolve to "orders.amount" (index 4)
    index = resolve_join_column_index(
        "amount",
        column_names,
        count,
        left_schema,
        right_schema
    );

    TEST_ASSERT_EQUAL(4, index);  // orders.amount

    // Test: "user_id" exists only in orders (right table)
    // Should resolve to "orders.user_id" (index 3)
    index = resolve_join_column_index(
        "user_id",
        column_names,
        count,
        left_schema,
        right_schema
    );

    TEST_ASSERT_EQUAL(3, index);  // orders.user_id

    // Test: Non-existent column "age" (should return -1)
    index = resolve_join_column_index(
        "age",
        column_names,
        count,
        left_schema,
        right_schema
    );

    TEST_ASSERT_EQUAL(-1, index);

    // Cleanup
    free_column_names(column_names, count);
    schema_free(left_schema);
    schema_free(right_schema);
}

/* ============================================================
 * P4.7 Test 18: Resolve JOIN Column Index - Ambiguous
 * ============================================================ */

/**
 * Test: resolve_join_column_index() with ambiguous column names.
 *
 * Both tables have "id" column. Should resolve to left table (left-precedence).
 */
void test_resolve_join_column_index_ambiguous(void) {
    // Setup
    size_t count;
    char** column_names = create_test_joined_column_names(&count);

    TableSchema* left_schema = create_test_users_schema_standalone();
    TableSchema* right_schema = create_test_orders_schema_standalone();

    // Test: "id" exists in both tables
    // Should resolve to "users.id" (index 0) due to left-precedence
    int index = resolve_join_column_index(
        "id",
        column_names,
        count,
        left_schema,
        right_schema
    );

    TEST_ASSERT_EQUAL(0, index);  // users.id (left-precedence)

    // Test: Explicitly request "orders.id" (should be index 2)
    index = resolve_join_column_index(
        "orders.id",
        column_names,
        count,
        left_schema,
        right_schema
    );

    TEST_ASSERT_EQUAL(2, index);  // orders.id

    // Cleanup
    free_column_names(column_names, count);
    schema_free(left_schema);
    schema_free(right_schema);
}

/* ============================================================
 * P4.7: Projection Test Helpers
 * ============================================================ */

/**
 * Create a full JOIN result for projection testing.
 * Columns: ["users.id", "users.name", "orders.id", "orders.user_id", "orders.amount"]
 * Rows: [(1, "Alice", 10, 1, 100), (1, "Alice", 20, 1, 200)]
 */
static ResultSet* create_test_full_join_result(void) {
    size_t count;
    char** column_names = create_test_joined_column_names(&count);

    ResultSet* result = result_set_create(column_names, count);

    // Free the original column_names array (result_set_create made its own copies)
    free_column_names(column_names, count);

    // Row 1: (1, "Alice", 10, 1, 100)
    Value** row1 = malloc(5 * sizeof(Value*));
    row1[0] = value_create_integer(1);       // users.id
    row1[1] = value_create_text("Alice");    // users.name
    row1[2] = value_create_integer(10);      // orders.id
    row1[3] = value_create_integer(1);       // orders.user_id
    row1[4] = value_create_integer(100);     // orders.amount

    result->rows = realloc(result->rows, (result->row_count + 1) * sizeof(Value**));
    result->rows[result->row_count] = row1;
    result->row_count++;

    // Row 2: (1, "Alice", 20, 1, 200)
    Value** row2 = malloc(5 * sizeof(Value*));
    row2[0] = value_create_integer(1);       // users.id
    row2[1] = value_create_text("Alice");    // users.name
    row2[2] = value_create_integer(20);      // orders.id
    row2[3] = value_create_integer(1);       // orders.user_id
    row2[4] = value_create_integer(200);     // orders.amount

    result->rows = realloc(result->rows, (result->row_count + 1) * sizeof(Value**));
    result->rows[result->row_count] = row2;
    result->row_count++;

    return result;
}

/* ============================================================
 * P4.7 Test 19: Apply Column Projection - Specific Columns
 * ============================================================ */

void test_apply_column_projection_specific_columns(void) {
    // Setup: Full ResultSet with all columns
    ResultSet* full_result = create_test_full_join_result();

    TableSchema* left_schema = create_test_users_schema_standalone();
    TableSchema* right_schema = create_test_orders_schema_standalone();

    // Projection: SELECT users.name, orders.amount
    char* requested_columns[] = {"users.name", "orders.amount"};
    size_t requested_count = 2;

    ResultSet* projected = apply_column_projection(
        full_result,
        requested_columns,
        requested_count,
        left_schema,
        right_schema
    );

    // Verify: Only 2 columns returned
    TEST_ASSERT_NOT_NULL(projected);
    TEST_ASSERT_EQUAL(2, projected->column_count);
    TEST_ASSERT_EQUAL_STRING("users.name", projected->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("orders.amount", projected->column_names[1]);

    // Verify: Row data correct
    TEST_ASSERT_EQUAL(2, projected->row_count);
    TEST_ASSERT_EQUAL_STRING("Alice", projected->rows[0][0]->data.text_value);
    TEST_ASSERT_EQUAL(100, projected->rows[0][1]->data.integer_value);

    TEST_ASSERT_EQUAL_STRING("Alice", projected->rows[1][0]->data.text_value);
    TEST_ASSERT_EQUAL(200, projected->rows[1][1]->data.integer_value);

    // Cleanup
    result_set_free(full_result);
    result_set_free(projected);
    schema_free(left_schema);
    schema_free(right_schema);
}

/* ============================================================
 * P4.7 Test 20: Apply Column Projection - SELECT *
 * ============================================================ */

void test_apply_column_projection_select_star(void) {
    // Setup
    ResultSet* full_result = create_test_full_join_result();

    TableSchema* left_schema = create_test_users_schema_standalone();
    TableSchema* right_schema = create_test_orders_schema_standalone();

    // columns=NULL means SELECT *
    ResultSet* projected = apply_column_projection(
        full_result,
        NULL,  // SELECT *
        0,
        left_schema,
        right_schema
    );

    // Verify: All columns returned (no filtering)
    TEST_ASSERT_NOT_NULL(projected);
    TEST_ASSERT_EQUAL(full_result->column_count, projected->column_count);
    TEST_ASSERT_EQUAL(full_result->row_count, projected->row_count);

    // Verify column names match
    for (size_t i = 0; i < projected->column_count; i++) {
        TEST_ASSERT_EQUAL_STRING(full_result->column_names[i], projected->column_names[i]);
    }

    // Cleanup
    result_set_free(full_result);
    result_set_free(projected);
    schema_free(left_schema);
    schema_free(right_schema);
}

/* ============================================================
 * P4.7 Test 21: Apply Column Projection - Unqualified
 * ============================================================ */

void test_apply_column_projection_unqualified(void) {
    // Setup
    ResultSet* full_result = create_test_full_join_result();

    TableSchema* left_schema = create_test_users_schema_standalone();
    TableSchema* right_schema = create_test_orders_schema_standalone();

    // Test: SELECT name, amount (unqualified)
    char* requested_columns[] = {"name", "amount"};
    size_t requested_count = 2;

    ResultSet* projected = apply_column_projection(
        full_result,
        requested_columns,
        requested_count,
        left_schema,
        right_schema
    );

    // Verify: Resolved with left-precedence
    TEST_ASSERT_NOT_NULL(projected);
    TEST_ASSERT_EQUAL(2, projected->column_count);
    TEST_ASSERT_EQUAL_STRING("users.name", projected->column_names[0]);  // Left-precedence
    TEST_ASSERT_EQUAL_STRING("orders.amount", projected->column_names[1]);

    // Cleanup
    result_set_free(full_result);
    result_set_free(projected);
    schema_free(left_schema);
    schema_free(right_schema);
}

/* ============================================================
 * P4.7 Test 22: Apply Column Projection - Invalid Column
 * ============================================================ */

void test_apply_column_projection_invalid_column(void) {
    // Setup
    ResultSet* full_result = create_test_full_join_result();

    TableSchema* left_schema = create_test_users_schema_standalone();
    TableSchema* right_schema = create_test_orders_schema_standalone();

    // Test: SELECT users.age (column doesn't exist)
    char* requested_columns[] = {"users.age"};
    size_t requested_count = 1;

    ResultSet* projected = apply_column_projection(
        full_result,
        requested_columns,
        requested_count,
        left_schema,
        right_schema
    );

    // Verify: Returns NULL (error case)
    TEST_ASSERT_NULL(projected);

    // Cleanup
    result_set_free(full_result);
    schema_free(left_schema);
    schema_free(right_schema);
}

/* ============================================================
 * P4.7 Test 23: JOIN with Column Projection Integration
 * ============================================================ */

void test_join_with_column_projection_integration(void) {
    // Setup: Create test tables
    // users: (1, "User1"), (2, "User2")
    // orders: (1, 1, 100), (2, 1, 200), (3, 2, 150)
    create_test_users_table(2);
    create_test_orders_with_user_ids();

    // Parse: SELECT users.name, orders.amount FROM users JOIN orders ON users.id = orders.user_id
    const char* sql = "SELECT users.name, orders.amount FROM users JOIN orders ON users.id = orders.user_id";
    Parser* parser;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);
    TEST_ASSERT_NOT_NULL(ast->select.join_clause);

    // Execute via executor (should apply projection)
    Executor* executor = executor_init(catalog, pager);
    ExecuteResult* exec_result = executor_execute(executor, ast);

    TEST_ASSERT_NOT_NULL(exec_result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, exec_result->status);
    TEST_ASSERT_NOT_NULL(exec_result->result_set);

    // Verify: Only 2 columns (not all 5)
    ResultSet* result = exec_result->result_set;
    TEST_ASSERT_EQUAL(2, result->column_count);
    TEST_ASSERT_EQUAL_STRING("users.name", result->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("orders.amount", result->column_names[1]);

    // Verify: 3 matching rows
    // (User1 has 2 orders: 100, 200; User2 has 1 order: 150)
    TEST_ASSERT_EQUAL(3, result->row_count);

    // Row 1: User1, 100
    TEST_ASSERT_EQUAL_STRING("User1", result->rows[0][0]->data.text_value);
    TEST_ASSERT_EQUAL(100, result->rows[0][1]->data.integer_value);

    // Row 2: User1, 200
    TEST_ASSERT_EQUAL_STRING("User1", result->rows[1][0]->data.text_value);
    TEST_ASSERT_EQUAL(200, result->rows[1][1]->data.integer_value);

    // Row 3: User2, 150
    TEST_ASSERT_EQUAL_STRING("User2", result->rows[2][0]->data.text_value);
    TEST_ASSERT_EQUAL(150, result->rows[2][1]->data.integer_value);

    // Cleanup
    execute_result_free(exec_result);
    executor_free(executor);
    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * P4.7 Test 24: Projection with Duplicate Column Names
 * ============================================================ */

void test_join_projection_duplicate_column_names(void) {
    // Both tables have "id" column
    // SELECT id FROM users JOIN orders ON users.id = orders.user_id
    // "id" should resolve to "users.id" (left-precedence)

    create_test_users_table(2);
    create_test_orders_with_user_ids();

    const char* sql = "SELECT id FROM users JOIN orders ON users.id = orders.user_id";
    Parser* parser;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    Executor* executor = executor_init(catalog, pager);
    ExecuteResult* result = executor_execute(executor, ast);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);

    // Verify: "id" resolved to "users.id" (left-precedence)
    TEST_ASSERT_EQUAL(1, result->result_set->column_count);
    TEST_ASSERT_EQUAL_STRING("users.id", result->result_set->column_names[0]);

    // Verify data: should be users.id values (1, 1, 2)
    TEST_ASSERT_EQUAL(3, result->result_set->row_count);
    TEST_ASSERT_EQUAL(1, result->result_set->rows[0][0]->data.integer_value);
    TEST_ASSERT_EQUAL(1, result->result_set->rows[1][0]->data.integer_value);
    TEST_ASSERT_EQUAL(2, result->result_set->rows[2][0]->data.integer_value);

    // Cleanup
    execute_result_free(result);
    executor_free(executor);
    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * P4.7 Test 25: All Columns from One Table
 * ============================================================ */

void test_join_projection_all_columns_from_one_table(void) {
    // SELECT users.id, users.name FROM users JOIN orders ...
    // Only columns from left table

    create_test_users_table(2);
    create_test_orders_with_user_ids();

    const char* sql = "SELECT users.id, users.name FROM users JOIN orders ON users.id = orders.user_id";
    Parser* parser;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    Executor* executor = executor_init(catalog, pager);
    ExecuteResult* result = executor_execute(executor, ast);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);

    // Verify: Only users columns
    TEST_ASSERT_EQUAL(2, result->result_set->column_count);
    TEST_ASSERT_EQUAL_STRING("users.id", result->result_set->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("users.name", result->result_set->column_names[1]);

    // Verify data
    TEST_ASSERT_EQUAL(3, result->result_set->row_count);
    TEST_ASSERT_EQUAL(1, result->result_set->rows[0][0]->data.integer_value);
    TEST_ASSERT_EQUAL_STRING("User1", result->result_set->rows[0][1]->data.text_value);

    // Cleanup
    execute_result_free(result);
    executor_free(executor);
    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * P4.7 Test 26: Mixed Qualified/Unqualified
 * ============================================================ */

void test_join_projection_mixed_qualified_unqualified(void) {
    // SELECT users.id, name, orders.amount FROM users JOIN orders ...
    // Mix of qualified and unqualified

    create_test_users_table(2);
    create_test_orders_with_user_ids();

    const char* sql = "SELECT users.id, name, orders.amount FROM users JOIN orders ON users.id = orders.user_id";
    Parser* parser;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    Executor* executor = executor_init(catalog, pager);
    ExecuteResult* result = executor_execute(executor, ast);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);

    // Verify: All 3 columns resolved correctly
    TEST_ASSERT_EQUAL(3, result->result_set->column_count);
    TEST_ASSERT_EQUAL_STRING("users.id", result->result_set->column_names[0]);
    TEST_ASSERT_EQUAL_STRING("users.name", result->result_set->column_names[1]);  // "name" → "users.name"
    TEST_ASSERT_EQUAL_STRING("orders.amount", result->result_set->column_names[2]);

    // Verify data
    TEST_ASSERT_EQUAL(3, result->result_set->row_count);
    TEST_ASSERT_EQUAL(1, result->result_set->rows[0][0]->data.integer_value);
    TEST_ASSERT_EQUAL_STRING("User1", result->result_set->rows[0][1]->data.text_value);
    TEST_ASSERT_EQUAL(100, result->result_set->rows[0][2]->data.integer_value);

    // Cleanup
    execute_result_free(result);
    executor_free(executor);
    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * P4.7 Test 27: Column Order Preserved
 * ============================================================ */

void test_join_projection_column_order_preserved(void) {
    // SELECT orders.amount, users.name FROM users JOIN orders ...
    // Order should match SELECT clause (right table column first)

    create_test_users_table(2);
    create_test_orders_with_user_ids();

    const char* sql = "SELECT orders.amount, users.name FROM users JOIN orders ON users.id = orders.user_id";
    Parser* parser;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    Executor* executor = executor_init(catalog, pager);
    ExecuteResult* result = executor_execute(executor, ast);

    TEST_ASSERT_NOT_NULL(result);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, result->status);

    // Verify: Order preserved (amount first, name second)
    TEST_ASSERT_EQUAL(2, result->result_set->column_count);
    TEST_ASSERT_EQUAL_STRING("orders.amount", result->result_set->column_names[0]);  // First
    TEST_ASSERT_EQUAL_STRING("users.name", result->result_set->column_names[1]);     // Second

    // Verify data order
    TEST_ASSERT_EQUAL(3, result->result_set->row_count);
    TEST_ASSERT_EQUAL(100, result->result_set->rows[0][0]->data.integer_value);  // amount first
    TEST_ASSERT_EQUAL_STRING("User1", result->result_set->rows[0][1]->data.text_value);  // name second

    // Cleanup
    execute_result_free(result);
    executor_free(executor);
    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * P4.7 Test 28: Nonexistent Column Error
 * ============================================================ */

void test_join_projection_nonexistent_column_error(void) {
    // SELECT users.age FROM users JOIN orders ...
    // "age" doesn't exist in users table

    create_test_users_table(2);
    create_test_orders_with_user_ids();

    const char* sql = "SELECT users.age FROM users JOIN orders ON users.id = orders.user_id";
    Parser* parser;
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);

    Executor* executor = executor_init(catalog, pager);
    ExecuteResult* result = executor_execute(executor, ast);

    TEST_ASSERT_NOT_NULL(result);

    // Verify: Error status
    TEST_ASSERT_EQUAL(STATUS_ERROR, result->status);
    TEST_ASSERT_NULL(result->result_set);
    TEST_ASSERT_NOT_NULL(result->message);

    // Cleanup
    execute_result_free(result);
    executor_free(executor);
    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * P4.8: Helper - Create users table with age column
 * ============================================================ */

/**
 * Create users table with age column for WHERE filtering tests.
 * Schema: (id INTEGER PRIMARY KEY, name TEXT, age INTEGER)
 */
static void create_test_users_with_age(void) {
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0},
        {.name = "age", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };
    TableSchema* schema = schema_create("users", columns, 3);
    TEST_ASSERT_NOT_NULL(schema);

    Status status = catalog_create_table(catalog, schema);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    // Insert data: (1, "Alice", 25), (2, "Bob", 18)
    TableEntry* entry = catalog_find_table(catalog, "users");
    TEST_ASSERT_NOT_NULL(entry);

    BTree btree = {pager, entry->root_page};

    // User 1: Alice, age 25
    Row* row1 = row_create(3);
    row_set_value(row1, 0, value_create_integer(1));
    row_set_value(row1, 1, value_create_text("Alice"));
    row_set_value(row1, 2, value_create_integer(25));
    u8* buffer1 = malloc(entry->schema->row_size);
    row_serialize(row1, entry->schema, buffer1);
    btree_insert(&btree, 1, buffer1, entry->schema->row_size);
    free(buffer1);
    row_free(row1);

    // User 2: Bob, age 18
    Row* row2 = row_create(3);
    row_set_value(row2, 0, value_create_integer(2));
    row_set_value(row2, 1, value_create_text("Bob"));
    row_set_value(row2, 2, value_create_integer(18));
    u8* buffer2 = malloc(entry->schema->row_size);
    row_serialize(row2, entry->schema, buffer2);
    btree_insert(&btree, 2, buffer2, entry->schema->row_size);
    free(buffer2);
    row_free(row2);
}

/**
 * Create test users schema with age column (without catalog).
 */
static TableSchema* create_test_users_with_age_schema_standalone(void) {
    Column columns[] = {
        {.name = "id", .type = TYPE_INTEGER, .is_primary_key = true, .offset = 0},
        {.name = "name", .type = TYPE_TEXT, .is_primary_key = false, .offset = 0},
        {.name = "age", .type = TYPE_INTEGER, .is_primary_key = false, .offset = 0}
    };
    return schema_create("users", columns, 3);
}

/* ============================================================
 * P4.8 Test 29: Filter JOIN Result - Qualified Column
 * ============================================================ */

/**
 * Test: filter_join_result_where() with qualified column name.
 * WHERE users.age > 20
 */
void test_filter_join_result_where_qualified(void) {
    // Setup: Create users with age and orders
    create_test_users_with_age();      // (1, "Alice", 25), (2, "Bob", 18)
    create_test_orders_with_user_ids(); // (1, 1, 100), (2, 1, 200), (3, 2, 150)

    // Parse SQL with WHERE clause
    Parser* parser;
    const char* sql = "SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 20";
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_EQUAL(AST_SELECT, ast->type);
    TEST_ASSERT_NOT_NULL(ast->select.where);

    // Execute JOIN to get full result
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = ast->select.join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* joined_result = execute_nested_loop_join(&ctx);
    TEST_ASSERT_NOT_NULL(joined_result);
    TEST_ASSERT_EQUAL(3, joined_result->row_count);  // All 3 matches before filtering

    // Apply WHERE filtering
    ResultSet* filtered_result = filter_join_result_where(
        joined_result,
        ast->select.where,
        users->schema,
        orders->schema
    );

    // Verify: Only Alice's rows (age 25 > 20) should remain
    TEST_ASSERT_NOT_NULL(filtered_result);
    TEST_ASSERT_EQUAL(2, filtered_result->row_count);  // Alice has 2 orders
    TEST_ASSERT_EQUAL(6, filtered_result->column_count);  // users(id, name, age) + orders(id, user_id, amount)

    // Verify first row: Alice
    TEST_ASSERT_EQUAL(1, filtered_result->rows[0][0]->data.integer_value);  // users.id
    TEST_ASSERT_EQUAL_STRING("Alice", filtered_result->rows[0][1]->data.text_value);  // users.name
    TEST_ASSERT_EQUAL(25, filtered_result->rows[0][2]->data.integer_value);  // users.age

    // Verify second row: Also Alice
    TEST_ASSERT_EQUAL(1, filtered_result->rows[1][0]->data.integer_value);
    TEST_ASSERT_EQUAL_STRING("Alice", filtered_result->rows[1][1]->data.text_value);
    TEST_ASSERT_EQUAL(25, filtered_result->rows[1][2]->data.integer_value);

    // Cleanup
    result_set_free(joined_result);
    result_set_free(filtered_result);
    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * P4.8 Test 30: Filter JOIN Result - Unqualified Column
 * ============================================================ */

/**
 * Test: filter_join_result_where() with unqualified column name.
 * WHERE age > 20 (should resolve to users.age via left-precedence)
 */
void test_filter_join_result_where_unqualified(void) {
    // Setup
    create_test_users_with_age();
    create_test_orders_with_user_ids();

    // Parse with unqualified WHERE
    Parser* parser;
    const char* sql = "SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE age > 20";
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_NOT_NULL(ast->select.where);

    // Execute JOIN
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = ast->select.join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* joined_result = execute_nested_loop_join(&ctx);
    TEST_ASSERT_NOT_NULL(joined_result);

    // Apply WHERE filtering
    ResultSet* filtered_result = filter_join_result_where(
        joined_result,
        ast->select.where,
        users->schema,
        orders->schema
    );

    // Verify: Same as qualified version (left-precedence resolved "age" to "users.age")
    TEST_ASSERT_NOT_NULL(filtered_result);
    TEST_ASSERT_EQUAL(2, filtered_result->row_count);  // Alice's 2 orders

    // Cleanup
    result_set_free(joined_result);
    result_set_free(filtered_result);
    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * P4.8 Test 31: Filter JOIN Result - Complex Condition (AND)
 * ============================================================ */

/**
 * Test: filter_join_result_where() with complex AND condition.
 * WHERE users.age > 20 AND orders.amount > 100
 */
void test_filter_join_result_where_complex_and(void) {
    // Setup
    create_test_users_with_age();
    create_test_orders_with_user_ids();

    // Parse with complex WHERE
    Parser* parser;
    const char* sql = "SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 20 AND orders.amount > 100";
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_NOT_NULL(ast->select.where);

    // Execute JOIN
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = ast->select.join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* joined_result = execute_nested_loop_join(&ctx);
    TEST_ASSERT_NOT_NULL(joined_result);

    // Apply WHERE filtering
    ResultSet* filtered_result = filter_join_result_where(
        joined_result,
        ast->select.where,
        users->schema,
        orders->schema
    );

    // Verify: Only Alice (age 25 > 20) with order amount > 100
    // Orders: (1, 1, 100), (2, 1, 200), (3, 2, 150)
    // Alice has orders 100 and 200 - only 200 > 100
    TEST_ASSERT_NOT_NULL(filtered_result);
    TEST_ASSERT_EQUAL(1, filtered_result->row_count);  // Only order 2 (amount 200)

    // Verify: Alice with order amount 200
    TEST_ASSERT_EQUAL(1, filtered_result->rows[0][0]->data.integer_value);  // users.id
    TEST_ASSERT_EQUAL_STRING("Alice", filtered_result->rows[0][1]->data.text_value);
    TEST_ASSERT_EQUAL(200, filtered_result->rows[0][5]->data.integer_value);  // orders.amount

    // Cleanup
    result_set_free(joined_result);
    result_set_free(filtered_result);
    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * P4.8 Test 32: Filter JOIN Result - NULL WHERE (No Filtering)
 * ============================================================ */

/**
 * Test: filter_join_result_where() with NULL WHERE clause.
 * Should return all rows (cloned).
 */
void test_filter_join_result_where_null(void) {
    // Setup
    create_test_users_with_age();
    create_test_orders_with_user_ids();

    // Execute JOIN without WHERE clause
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = NULL,  // Simple equality for this test
        .catalog = catalog,
        .pager = pager
    };

    // Parse to get ON condition
    Parser* parser;
    Status status = parser_init("SELECT * FROM users JOIN orders ON users.id = orders.user_id", &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);
    ASTNode* ast = parser_parse(parser);
    ctx.on_condition = ast->select.join_clause->on_condition;

    ResultSet* joined_result = execute_nested_loop_join(&ctx);
    TEST_ASSERT_NOT_NULL(joined_result);
    size_t original_count = joined_result->row_count;

    // Apply WHERE filtering with NULL WHERE clause
    ResultSet* filtered_result = filter_join_result_where(
        joined_result,
        NULL,  // No WHERE clause
        users->schema,
        orders->schema
    );

    // Verify: All rows returned (no filtering)
    TEST_ASSERT_NOT_NULL(filtered_result);
    TEST_ASSERT_EQUAL(original_count, filtered_result->row_count);
    TEST_ASSERT_EQUAL(joined_result->column_count, filtered_result->column_count);

    // Cleanup
    result_set_free(joined_result);
    result_set_free(filtered_result);
    ast_free(ast);
    parser_free(parser);
}

/* ============================================================
 * P4.8 Test 33: Filter JOIN Result - No Matches
 * ============================================================ */

/**
 * Test: filter_join_result_where() with condition that matches nothing.
 * WHERE users.age > 999
 */
void test_filter_join_result_where_no_matches(void) {
    // Setup
    create_test_users_with_age();
    create_test_orders_with_user_ids();

    // Parse with impossible condition
    Parser* parser;
    const char* sql = "SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 999";
    Status status = parser_init(sql, &parser);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, status);

    ASTNode* ast = parser_parse(parser);
    TEST_ASSERT_NOT_NULL(ast);
    TEST_ASSERT_NOT_NULL(ast->select.where);

    // Execute JOIN
    TableEntry* users = catalog_find_table(catalog, "users");
    TableEntry* orders = catalog_find_table(catalog, "orders");

    JoinContext ctx = {
        .left_table = users,
        .right_table = orders,
        .on_condition = ast->select.join_clause->on_condition,
        .catalog = catalog,
        .pager = pager
    };

    ResultSet* joined_result = execute_nested_loop_join(&ctx);
    TEST_ASSERT_NOT_NULL(joined_result);
    TEST_ASSERT(joined_result->row_count > 0);  // Has rows before filtering

    // Apply WHERE filtering
    ResultSet* filtered_result = filter_join_result_where(
        joined_result,
        ast->select.where,
        users->schema,
        orders->schema
    );

    // Verify: Empty result (no matches)
    TEST_ASSERT_NOT_NULL(filtered_result);
    TEST_ASSERT_EQUAL(0, filtered_result->row_count);
    TEST_ASSERT_EQUAL(joined_result->column_count, filtered_result->column_count);  // Columns still defined

    // Cleanup
    result_set_free(joined_result);
    result_set_free(filtered_result);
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

    // P4.7: Column projection tests
    RUN_TEST(test_resolve_join_column_index_qualified);
    RUN_TEST(test_resolve_join_column_index_unqualified);
    RUN_TEST(test_resolve_join_column_index_ambiguous);
    RUN_TEST(test_apply_column_projection_specific_columns);
    RUN_TEST(test_apply_column_projection_select_star);
    RUN_TEST(test_apply_column_projection_unqualified);
    RUN_TEST(test_apply_column_projection_invalid_column);
    RUN_TEST(test_join_with_column_projection_integration);

    // P4.7: Edge case tests
    RUN_TEST(test_join_projection_duplicate_column_names);
    RUN_TEST(test_join_projection_all_columns_from_one_table);
    RUN_TEST(test_join_projection_mixed_qualified_unqualified);
    RUN_TEST(test_join_projection_column_order_preserved);
    RUN_TEST(test_join_projection_nonexistent_column_error);

    // P4.8: WHERE filtering tests
    RUN_TEST(test_filter_join_result_where_qualified);
    RUN_TEST(test_filter_join_result_where_unqualified);
    RUN_TEST(test_filter_join_result_where_complex_and);
    RUN_TEST(test_filter_join_result_where_null);
    RUN_TEST(test_filter_join_result_where_no_matches);

    return UNITY_END();
}
