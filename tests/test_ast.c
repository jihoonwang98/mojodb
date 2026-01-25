#define _POSIX_C_SOURCE 200809L
#include "unity.h"
#include "../include/ast.h"
#include <stdlib.h>
#include <string.h>

/* ============================================================
 * Unity Setup/Teardown
 * ============================================================ */

void setUp(void) {
    /* Called before each test */
}

void tearDown(void) {
    /* Called after each test */
}

/* ============================================================
 * Test Cases: Value
 * ============================================================ */

void test_value_create_integer(void) {
    Value* val = value_create_integer(42);
    TEST_ASSERT_NOT_NULL(val);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, val->type);
    TEST_ASSERT_EQUAL(42, val->data.integer_value);
    value_free(val);
}

void test_value_create_text(void) {
    Value* val = value_create_text("Hello");
    TEST_ASSERT_NOT_NULL(val);
    TEST_ASSERT_EQUAL(TYPE_TEXT, val->type);
    TEST_ASSERT_NOT_NULL(val->data.text_value);
    TEST_ASSERT_EQUAL_STRING("Hello", val->data.text_value);
    value_free(val);
}

void test_value_create_korean_text(void) {
    Value* val = value_create_text("안녕하세요");
    TEST_ASSERT_NOT_NULL(val);
    TEST_ASSERT_EQUAL(TYPE_TEXT, val->type);
    TEST_ASSERT_NOT_NULL(val->data.text_value);
    TEST_ASSERT_EQUAL_STRING("안녕하세요", val->data.text_value);
    value_free(val);
}

void test_value_free_null(void) {
    // Should not crash
    value_free(NULL);
}

/* ============================================================
 * Test Cases: ColumnDef
 * ============================================================ */

void test_column_def_create_integer(void) {
    ColumnDef* col = column_def_create("id", TYPE_INTEGER, true);
    TEST_ASSERT_NOT_NULL(col);
    TEST_ASSERT_EQUAL_STRING("id", col->column_name);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, col->type);
    TEST_ASSERT_TRUE(col->is_primary_key);
    column_def_free(col);
}

void test_column_def_create_text(void) {
    ColumnDef* col = column_def_create("name", TYPE_TEXT, false);
    TEST_ASSERT_NOT_NULL(col);
    TEST_ASSERT_EQUAL_STRING("name", col->column_name);
    TEST_ASSERT_EQUAL(TYPE_TEXT, col->type);
    TEST_ASSERT_FALSE(col->is_primary_key);
    column_def_free(col);
}

void test_column_def_create_korean_name(void) {
    ColumnDef* col = column_def_create("이름", TYPE_TEXT, false);
    TEST_ASSERT_NOT_NULL(col);
    TEST_ASSERT_EQUAL_STRING("이름", col->column_name);
    TEST_ASSERT_EQUAL(TYPE_TEXT, col->type);
    column_def_free(col);
}

void test_column_def_free_null(void) {
    // Should not crash
    column_def_free(NULL);
}

/* ============================================================
 * Test Cases: WhereClause
 * ============================================================ */

void test_where_clause_create_equals(void) {
    Value* val = value_create_integer(20);
    WhereClause* where = where_clause_create("age", TOKEN_EQUALS, val);
    TEST_ASSERT_NOT_NULL(where);
    TEST_ASSERT_EQUAL_STRING("age", where->column_name);
    TEST_ASSERT_EQUAL(TOKEN_EQUALS, where->operator);
    TEST_ASSERT_NOT_NULL(where->value);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, where->value->type);
    TEST_ASSERT_EQUAL(20, where->value->data.integer_value);
    where_clause_free(where);
}

void test_where_clause_create_gt(void) {
    Value* val = value_create_integer(18);
    WhereClause* where = where_clause_create("age", TOKEN_GT, val);
    TEST_ASSERT_NOT_NULL(where);
    TEST_ASSERT_EQUAL(TOKEN_GT, where->operator);
    TEST_ASSERT_EQUAL(18, where->value->data.integer_value);
    where_clause_free(where);
}

void test_where_clause_free_null(void) {
    // Should not crash
    where_clause_free(NULL);
}

/* ============================================================
 * Test Cases: CreateTableNode
 * ============================================================ */

void test_create_table_node_simple(void) {
    ColumnDef* columns = malloc(2 * sizeof(ColumnDef));
    columns[0].column_name = strdup("id");
    columns[0].type = TYPE_INTEGER;
    columns[0].is_primary_key = true;
    columns[1].column_name = strdup("name");
    columns[1].type = TYPE_TEXT;
    columns[1].is_primary_key = false;

    CreateTableNode* node = create_table_node_create("users", columns, 2);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_CREATE_TABLE, node->type);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);
    TEST_ASSERT_EQUAL(2, node->column_count);
    TEST_ASSERT_EQUAL_STRING("id", node->columns[0].column_name);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, node->columns[0].type);
    TEST_ASSERT_TRUE(node->columns[0].is_primary_key);
    TEST_ASSERT_EQUAL_STRING("name", node->columns[1].column_name);
    TEST_ASSERT_EQUAL(TYPE_TEXT, node->columns[1].type);
    TEST_ASSERT_FALSE(node->columns[1].is_primary_key);

    ast_free((ASTNode*)node);
}

void test_create_table_node_korean_table_name(void) {
    ColumnDef* columns = malloc(sizeof(ColumnDef));
    columns[0].column_name = strdup("id");
    columns[0].type = TYPE_INTEGER;
    columns[0].is_primary_key = true;

    CreateTableNode* node = create_table_node_create("사용자", columns, 1);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL_STRING("사용자", node->table_name);

    ast_free((ASTNode*)node);
}

/* ============================================================
 * Test Cases: InsertNode
 * ============================================================ */

void test_insert_node_all_columns(void) {
    Value** values = malloc(2 * sizeof(Value*));
    values[0] = value_create_integer(1);
    values[1] = value_create_text("Alice");

    InsertNode* node = insert_node_create("users", NULL, 0, values, 2);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_INSERT, node->type);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);
    TEST_ASSERT_NULL(node->columns);
    TEST_ASSERT_EQUAL(0, node->column_count);
    TEST_ASSERT_EQUAL(2, node->value_count);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, node->values[0]->type);
    TEST_ASSERT_EQUAL(1, node->values[0]->data.integer_value);
    TEST_ASSERT_EQUAL(TYPE_TEXT, node->values[1]->type);
    TEST_ASSERT_EQUAL_STRING("Alice", node->values[1]->data.text_value);

    ast_free((ASTNode*)node);
}

void test_insert_node_specific_columns(void) {
    char** columns = malloc(2 * sizeof(char*));
    columns[0] = strdup("name");
    columns[1] = strdup("age");

    Value** values = malloc(2 * sizeof(Value*));
    values[0] = value_create_text("Bob");
    values[1] = value_create_integer(30);

    InsertNode* node = insert_node_create("users", columns, 2, values, 2);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);
    TEST_ASSERT_NOT_NULL(node->columns);
    TEST_ASSERT_EQUAL(2, node->column_count);
    TEST_ASSERT_EQUAL_STRING("name", node->columns[0]);
    TEST_ASSERT_EQUAL_STRING("age", node->columns[1]);

    ast_free((ASTNode*)node);
}

/* ============================================================
 * Test Cases: SelectNode
 * ============================================================ */

void test_select_node_all_columns(void) {
    SelectNode* node = select_node_create(NULL, 0, "users", NULL, NULL);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_SELECT, node->type);
    TEST_ASSERT_NULL(node->columns);
    TEST_ASSERT_EQUAL(0, node->column_count);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);
    TEST_ASSERT_NULL(node->where);

    ast_free((ASTNode*)node);
}

void test_select_node_specific_columns(void) {
    char** columns = malloc(2 * sizeof(char*));
    columns[0] = strdup("id");
    columns[1] = strdup("name");

    SelectNode* node = select_node_create(columns, 2, "users", NULL, NULL);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_NOT_NULL(node->columns);
    TEST_ASSERT_EQUAL(2, node->column_count);
    TEST_ASSERT_EQUAL_STRING("id", node->columns[0]);
    TEST_ASSERT_EQUAL_STRING("name", node->columns[1]);

    ast_free((ASTNode*)node);
}

void test_select_node_with_where(void) {
    // Build WHERE clause: age > 20
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(20))
    );

    SelectNode* node = select_node_create(NULL, 0, "users", NULL, where);
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_NOT_NULL(node->where);
    TEST_ASSERT_EQUAL(AST_CONDITION, node->where->type);

    ast_free((ASTNode*)node);
}

/* ============================================================
 * Test Cases: DropTableNode
 * ============================================================ */

void test_drop_table_node(void) {
    DropTableNode* node = drop_table_node_create("users");
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_DROP_TABLE, node->type);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);

    ast_free((ASTNode*)node);
}

/* ============================================================
 * Test Cases: AST Node Type Name
 * ============================================================ */

void test_ast_node_type_name(void) {
    TEST_ASSERT_EQUAL_STRING("CREATE_TABLE", ast_node_type_name(AST_CREATE_TABLE));
    TEST_ASSERT_EQUAL_STRING("INSERT", ast_node_type_name(AST_INSERT));
    TEST_ASSERT_EQUAL_STRING("SELECT", ast_node_type_name(AST_SELECT));
    TEST_ASSERT_EQUAL_STRING("DROP_TABLE", ast_node_type_name(AST_DROP_TABLE));
}

/* ============================================================
 * Test Cases: Memory Management
 * ============================================================ */

void test_ast_free_null(void) {
    // Should not crash
    ast_free(NULL);
}

void test_complex_ast_tree(void) {
    // Create a complex AST with nested structures
    char** columns = malloc(3 * sizeof(char*));
    columns[0] = strdup("id");
    columns[1] = strdup("name");
    columns[2] = strdup("age");

    // Build WHERE clause: age >= 25
    ASTNode* where = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GE,
        (ASTNode*)literal_node_create(value_create_integer(25))
    );

    SelectNode* node = select_node_create(columns, 3, "users", NULL, where);

    // Verify structure
    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(3, node->column_count);
    TEST_ASSERT_NOT_NULL(node->where);

    // Free everything - should not leak
    ast_free((ASTNode*)node);
}

/* ============================================================
 * Test Cases: P3.2 - WHERE Expression Nodes
 * ============================================================ */

void test_identifier_node_create(void) {
    IdentifierNode* node = identifier_node_create("age");

    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_IDENTIFIER, node->type);
    TEST_ASSERT_EQUAL_STRING("age", node->name);

    ast_free((ASTNode*)node);
}

void test_literal_node_create_integer(void) {
    Value* val = value_create_integer(20);
    LiteralNode* node = literal_node_create(val);

    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_LITERAL, node->type);
    TEST_ASSERT_NOT_NULL(node->value);
    TEST_ASSERT_EQUAL(TYPE_INTEGER, node->value->type);
    TEST_ASSERT_EQUAL(20, node->value->data.integer_value);

    ast_free((ASTNode*)node);
}

void test_literal_node_create_text(void) {
    Value* val = value_create_text("Alice");
    LiteralNode* node = literal_node_create(val);

    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_LITERAL, node->type);
    TEST_ASSERT_NOT_NULL(node->value);
    TEST_ASSERT_EQUAL(TYPE_TEXT, node->value->type);
    TEST_ASSERT_EQUAL_STRING("Alice", node->value->data.text_value);

    ast_free((ASTNode*)node);
}

void test_condition_node_create_simple(void) {
    // Build: age > 20
    ASTNode* left = (ASTNode*)identifier_node_create("age");
    ASTNode* right = (ASTNode*)literal_node_create(value_create_integer(20));
    ConditionNode* node = condition_node_create(left, TOKEN_GT, right);

    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_CONDITION, node->type);
    TEST_ASSERT_EQUAL(TOKEN_GT, node->operator);
    TEST_ASSERT_NOT_NULL(node->left_operand);
    TEST_ASSERT_EQUAL(AST_IDENTIFIER, node->left_operand->type);
    TEST_ASSERT_NOT_NULL(node->right_operand);
    TEST_ASSERT_EQUAL(AST_LITERAL, node->right_operand->type);

    ast_free((ASTNode*)node);
}

void test_logical_op_node_create_and(void) {
    // Build: age > 20 AND name = 'Alice'

    // Left condition: age > 20
    ASTNode* left_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(20))
    );

    // Right condition: name = 'Alice'
    ASTNode* right_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("Alice"))
    );

    // Combine with AND
    LogicalOpNode* node = logical_op_node_create(left_cond, TOKEN_AND, right_cond);

    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, node->type);
    TEST_ASSERT_EQUAL(TOKEN_AND, node->operator);
    TEST_ASSERT_NOT_NULL(node->left_condition);
    TEST_ASSERT_EQUAL(AST_CONDITION, node->left_condition->type);
    TEST_ASSERT_NOT_NULL(node->right_condition);
    TEST_ASSERT_EQUAL(AST_CONDITION, node->right_condition->type);

    ast_free((ASTNode*)node);
}

void test_logical_op_node_create_korean_operators(void) {
    // Build: age > 20 그리고 name = 'Alice'

    ASTNode* left_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("age"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(20))
    );

    ASTNode* right_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("name"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("Alice"))
    );

    // Use Korean AND operator
    LogicalOpNode* node = logical_op_node_create(left_cond, TOKEN_그리고, right_cond);

    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, node->type);
    TEST_ASSERT_EQUAL(TOKEN_그리고, node->operator);

    ast_free((ASTNode*)node);
}

void test_nested_logical_operators(void) {
    // Build: (age > 20 AND name = 'Alice') OR status = 'active'

    // Inner AND: age > 20 AND name = 'Alice'
    ASTNode* inner_and = (ASTNode*)logical_op_node_create(
        (ASTNode*)condition_node_create(
            (ASTNode*)identifier_node_create("age"),
            TOKEN_GT,
            (ASTNode*)literal_node_create(value_create_integer(20))
        ),
        TOKEN_AND,
        (ASTNode*)condition_node_create(
            (ASTNode*)identifier_node_create("name"),
            TOKEN_EQUALS,
            (ASTNode*)literal_node_create(value_create_text("Alice"))
        )
    );

    // Right condition: status = 'active'
    ASTNode* right_cond = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("status"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_text("active"))
    );

    // Outer OR
    LogicalOpNode* node = logical_op_node_create(inner_and, TOKEN_OR, right_cond);

    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, node->type);
    TEST_ASSERT_EQUAL(TOKEN_OR, node->operator);
    TEST_ASSERT_NOT_NULL(node->left_condition);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, node->left_condition->type);  // Nested AND
    TEST_ASSERT_NOT_NULL(node->right_condition);
    TEST_ASSERT_EQUAL(AST_CONDITION, node->right_condition->type);

    ast_free((ASTNode*)node);
}

void test_all_comparison_operators(void) {
    TokenType operators[] = {
        TOKEN_EQUALS, TOKEN_NE, TOKEN_LT,
        TOKEN_GT, TOKEN_LE, TOKEN_GE
    };

    for (int i = 0; i < 6; i++) {
        ASTNode* left = (ASTNode*)identifier_node_create("col");
        ASTNode* right = (ASTNode*)literal_node_create(value_create_integer(10));
        ConditionNode* node = condition_node_create(left, operators[i], right);

        TEST_ASSERT_NOT_NULL(node);
        TEST_ASSERT_EQUAL(AST_CONDITION, node->type);
        TEST_ASSERT_EQUAL(operators[i], node->operator);

        ast_free((ASTNode*)node);
    }
}

void test_where_expression_memory_management(void) {
    // Complex expression to test recursive memory cleanup
    // Build: ((a = 1 AND b = 2) OR c = 3) AND d = 4

    ASTNode* a_eq_1 = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("a"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(1))
    );

    ASTNode* b_eq_2 = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("b"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(2))
    );

    ASTNode* a_and_b = (ASTNode*)logical_op_node_create(a_eq_1, TOKEN_AND, b_eq_2);

    ASTNode* c_eq_3 = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("c"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(3))
    );

    ASTNode* left_or = (ASTNode*)logical_op_node_create(a_and_b, TOKEN_OR, c_eq_3);

    ASTNode* d_eq_4 = (ASTNode*)condition_node_create(
        (ASTNode*)identifier_node_create("d"),
        TOKEN_EQUALS,
        (ASTNode*)literal_node_create(value_create_integer(4))
    );

    LogicalOpNode* root = logical_op_node_create(left_or, TOKEN_AND, d_eq_4);

    TEST_ASSERT_NOT_NULL(root);

    // Free entire tree - should not leak
    ast_free((ASTNode*)root);
}

/* ============================================================
 * Test Cases: P4.2 - JOIN AST Nodes
 * ============================================================ */

// Test 1: Qualified identifier creation
void test_qualified_identifier_node_create(void) {
    QualifiedIdentifierNode* node = qualified_identifier_node_create(
        "users", "id"
    );

    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_QUALIFIED_IDENTIFIER, node->type);
    TEST_ASSERT_EQUAL_STRING("users", node->table_name);
    TEST_ASSERT_EQUAL_STRING("id", node->column_name);

    ast_free((ASTNode*)node);
}

// Test 2: Qualified identifier without table (unqualified)
void test_qualified_identifier_unqualified(void) {
    QualifiedIdentifierNode* node = qualified_identifier_node_create(
        NULL, "name"
    );

    TEST_ASSERT_NOT_NULL(node);
    TEST_ASSERT_EQUAL(AST_QUALIFIED_IDENTIFIER, node->type);
    TEST_ASSERT_NULL(node->table_name);
    TEST_ASSERT_EQUAL_STRING("name", node->column_name);

    ast_free((ASTNode*)node);
}

// Test 3: Single JOIN clause creation
void test_join_clause_node_create(void) {
    // Create simple ON condition: users.id = orders.user_id
    ASTNode* left = (ASTNode*)qualified_identifier_node_create("users", "id");
    ASTNode* right = (ASTNode*)qualified_identifier_node_create("orders", "user_id");
    ASTNode* condition = (ASTNode*)condition_node_create(
        left, TOKEN_EQUALS, right
    );

    JoinClauseNode* join = join_clause_node_create("orders", condition);

    TEST_ASSERT_NOT_NULL(join);
    TEST_ASSERT_EQUAL(AST_JOIN_CLAUSE, join->type);
    TEST_ASSERT_EQUAL_STRING("orders", join->table_name);
    TEST_ASSERT_NOT_NULL(join->on_condition);
    TEST_ASSERT_NULL(join->next);

    ast_free((ASTNode*)join);
}

// Test 4: JOIN with simple condition
void test_join_clause_with_simple_condition(void) {
    // Build: users.id = orders.user_id
    ASTNode* condition = (ASTNode*)condition_node_create(
        (ASTNode*)qualified_identifier_node_create("users", "id"),
        TOKEN_EQUALS,
        (ASTNode*)qualified_identifier_node_create("orders", "user_id")
    );

    JoinClauseNode* join = join_clause_node_create("orders", condition);

    TEST_ASSERT_NOT_NULL(join);
    TEST_ASSERT_EQUAL(AST_CONDITION, join->on_condition->type);

    ast_free((ASTNode*)join);
}

// Test 5: JOIN with complex condition (AND)
void test_join_clause_with_complex_condition(void) {
    // Build: users.id = orders.user_id AND orders.amount > 100
    ASTNode* cond1 = (ASTNode*)condition_node_create(
        (ASTNode*)qualified_identifier_node_create("users", "id"),
        TOKEN_EQUALS,
        (ASTNode*)qualified_identifier_node_create("orders", "user_id")
    );

    ASTNode* cond2 = (ASTNode*)condition_node_create(
        (ASTNode*)qualified_identifier_node_create("orders", "amount"),
        TOKEN_GT,
        (ASTNode*)literal_node_create(value_create_integer(100))
    );

    ASTNode* complex_condition = (ASTNode*)logical_op_node_create(
        cond1, TOKEN_AND, cond2
    );

    JoinClauseNode* join = join_clause_node_create("orders", complex_condition);

    TEST_ASSERT_NOT_NULL(join);
    TEST_ASSERT_EQUAL(AST_LOGICAL_OP, join->on_condition->type);

    ast_free((ASTNode*)join);
}

// Test 6: Multiple JOIN clauses (chaining)
void test_multiple_join_clauses(void) {
    // First JOIN: orders ON users.id = orders.user_id
    ASTNode* cond1 = (ASTNode*)condition_node_create(
        (ASTNode*)qualified_identifier_node_create("users", "id"),
        TOKEN_EQUALS,
        (ASTNode*)qualified_identifier_node_create("orders", "user_id")
    );
    JoinClauseNode* join1 = join_clause_node_create("orders", cond1);

    // Second JOIN: products ON orders.product_id = products.id
    ASTNode* cond2 = (ASTNode*)condition_node_create(
        (ASTNode*)qualified_identifier_node_create("orders", "product_id"),
        TOKEN_EQUALS,
        (ASTNode*)qualified_identifier_node_create("products", "id")
    );
    JoinClauseNode* join2 = join_clause_node_create("products", cond2);

    // Chain them
    join1->next = join2;

    TEST_ASSERT_NOT_NULL(join1);
    TEST_ASSERT_NOT_NULL(join1->next);
    TEST_ASSERT_EQUAL_STRING("orders", join1->table_name);
    TEST_ASSERT_EQUAL_STRING("products", join1->next->table_name);
    TEST_ASSERT_NULL(join1->next->next);

    ast_free((ASTNode*)join1);  // Should cleanup entire chain
}

// Test 7: SELECT with JOIN integration
void test_select_with_join(void) {
    // SELECT * FROM users JOIN orders ON users.id = orders.user_id

    // Create JOIN clause
    ASTNode* on_cond = (ASTNode*)condition_node_create(
        (ASTNode*)qualified_identifier_node_create("users", "id"),
        TOKEN_EQUALS,
        (ASTNode*)qualified_identifier_node_create("orders", "user_id")
    );
    JoinClauseNode* join = join_clause_node_create("orders", on_cond);

    // Create SELECT with JOIN
    SelectNode* select = select_node_create(
        NULL,           // columns (NULL = *)
        0,              // column_count
        "users",        // table_name
        join,           // join_clause
        NULL            // where
    );

    TEST_ASSERT_NOT_NULL(select);
    TEST_ASSERT_EQUAL(AST_SELECT, select->type);
    TEST_ASSERT_EQUAL_STRING("users", select->table_name);
    TEST_ASSERT_NOT_NULL(select->join_clause);
    TEST_ASSERT_EQUAL_STRING("orders", select->join_clause->table_name);
    TEST_ASSERT_NULL(select->where);

    ast_free((ASTNode*)select);
}

// Test 8: JOIN memory cleanup
void test_join_memory_cleanup(void) {
    // Build complex structure and ensure no leaks
    ASTNode* on_cond = (ASTNode*)condition_node_create(
        (ASTNode*)qualified_identifier_node_create("users", "id"),
        TOKEN_EQUALS,
        (ASTNode*)qualified_identifier_node_create("orders", "user_id")
    );
    JoinClauseNode* join = join_clause_node_create("orders", on_cond);

    char** columns = malloc(2 * sizeof(char*));
    columns[0] = strdup("name");
    columns[1] = strdup("amount");

    SelectNode* select = select_node_create(
        columns, 2, "users", join, NULL
    );

    // This should free everything recursively
    ast_free((ASTNode*)select);

    // If we reach here without crash, memory management is correct
    TEST_ASSERT_TRUE(1);
}

/* ============================================================
 * Main Test Runner
 * ============================================================ */

int main(void) {
    UNITY_BEGIN();

    /* Value Tests */
    RUN_TEST(test_value_create_integer);
    RUN_TEST(test_value_create_text);
    RUN_TEST(test_value_create_korean_text);
    RUN_TEST(test_value_free_null);

    /* ColumnDef Tests */
    RUN_TEST(test_column_def_create_integer);
    RUN_TEST(test_column_def_create_text);
    RUN_TEST(test_column_def_create_korean_name);
    RUN_TEST(test_column_def_free_null);

    /* WhereClause Tests */
    RUN_TEST(test_where_clause_create_equals);
    RUN_TEST(test_where_clause_create_gt);
    RUN_TEST(test_where_clause_free_null);

    /* CreateTableNode Tests */
    RUN_TEST(test_create_table_node_simple);
    RUN_TEST(test_create_table_node_korean_table_name);

    /* InsertNode Tests */
    RUN_TEST(test_insert_node_all_columns);
    RUN_TEST(test_insert_node_specific_columns);

    /* SelectNode Tests */
    RUN_TEST(test_select_node_all_columns);
    RUN_TEST(test_select_node_specific_columns);
    RUN_TEST(test_select_node_with_where);

    /* DropTableNode Tests */
    RUN_TEST(test_drop_table_node);

    /* Utility Tests */
    RUN_TEST(test_ast_node_type_name);

    /* Memory Management Tests */
    RUN_TEST(test_ast_free_null);
    RUN_TEST(test_complex_ast_tree);

    /* P3.2: WHERE Expression Nodes */
    RUN_TEST(test_identifier_node_create);
    RUN_TEST(test_literal_node_create_integer);
    RUN_TEST(test_literal_node_create_text);
    RUN_TEST(test_condition_node_create_simple);
    RUN_TEST(test_logical_op_node_create_and);
    RUN_TEST(test_logical_op_node_create_korean_operators);
    RUN_TEST(test_nested_logical_operators);
    RUN_TEST(test_all_comparison_operators);
    RUN_TEST(test_where_expression_memory_management);

    /* P4.2: JOIN AST Nodes */
    RUN_TEST(test_qualified_identifier_node_create);
    RUN_TEST(test_qualified_identifier_unqualified);
    RUN_TEST(test_join_clause_node_create);
    RUN_TEST(test_join_clause_with_simple_condition);
    RUN_TEST(test_join_clause_with_complex_condition);
    RUN_TEST(test_multiple_join_clauses);
    RUN_TEST(test_select_with_join);
    RUN_TEST(test_join_memory_cleanup);

    return UNITY_END();
}
