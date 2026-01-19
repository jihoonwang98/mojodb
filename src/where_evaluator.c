#include "../include/where_evaluator.h"
#include <string.h>

/* ============================================================
 * Forward Declarations
 * ============================================================ */

static bool evaluate_condition(ConditionNode* cond, const Row* row, const TableSchema* schema);
static bool evaluate_logical_op(LogicalOpNode* logical, const Row* row, const TableSchema* schema);
static Value* evaluate_operand(ASTNode* operand, const Row* row, const TableSchema* schema);
static bool compare_values(Value* left, TokenType operator, Value* right);

/* ============================================================
 * Public API
 * ============================================================ */

/**
 * Evaluate WHERE clause expression against a row.
 *
 * Recursively evaluates WHERE AST and returns true if the row matches
 * the condition, false otherwise.
 *
 * @param where_expr  WHERE AST (NULL = no filter, returns true)
 * @param row         Row to evaluate against
 * @param schema      Table schema for column lookup
 * @return            true if row matches, false otherwise
 */
bool where_evaluate(ASTNode* where_expr, const Row* row, const TableSchema* schema) {
    // NULL WHERE = no filter = all rows match
    if (!where_expr) {
        return true;
    }

    if (!row || !schema) {
        return false;
    }

    // Dispatch based on node type
    switch (where_expr->type) {
        case AST_CONDITION:
            return evaluate_condition((ConditionNode*)where_expr, row, schema);

        case AST_LOGICAL_OP:
            return evaluate_logical_op((LogicalOpNode*)where_expr, row, schema);

        default:
            return false;
    }
}

/* ============================================================
 * Operand Evaluation
 * ============================================================ */

/**
 * Get Value* from IDENTIFIER or LITERAL (borrowed, don't free).
 *
 * For IDENTIFIER nodes, looks up the column in the schema and returns
 * a pointer to the value in the row.
 *
 * For LITERAL nodes, returns the literal value directly.
 *
 * @param operand  AST node (IDENTIFIER or LITERAL)
 * @param row      Row to get values from
 * @param schema   Schema for column lookup
 * @return         Pointer to Value (borrowed), or NULL on error
 */
static Value* evaluate_operand(ASTNode* operand, const Row* row, const TableSchema* schema) {
    if (!operand || !row || !schema) {
        return NULL;
    }

    switch (operand->type) {
        case AST_IDENTIFIER: {
            IdentifierNode* id = (IdentifierNode*)operand;

            // Find column index
            int col_index = schema_find_column_index(schema, id->name);
            if (col_index < 0) {
                return NULL;  // Column not found
            }

            // Return pointer to row value (borrowed)
            return &row->values[col_index];
        }

        case AST_LITERAL: {
            LiteralNode* lit = (LiteralNode*)operand;
            return lit->value;
        }

        default:
            return NULL;
    }
}

/* ============================================================
 * Value Comparison
 * ============================================================ */

/**
 * Compare two values using operator (handles INTEGER and TEXT).
 *
 * Supports all 6 comparison operators: =, !=, <, >, <=, >=
 * For INTEGER: Direct numeric comparison
 * For TEXT: Lexicographic comparison using strcmp()
 *
 * @param left      Left operand value
 * @param operator  Comparison operator
 * @param right     Right operand value
 * @return          true if comparison is true, false otherwise
 */
static bool compare_values(Value* left, TokenType operator, Value* right) {
    if (!left || !right) {
        return false;
    }

    // Type mismatch = no match
    if (left->type != right->type) {
        return false;
    }

    // INTEGER comparisons
    if (left->type == TYPE_INTEGER) {
        i64 lval = left->data.integer_value;
        i64 rval = right->data.integer_value;

        switch (operator) {
            case TOKEN_EQUALS:  return lval == rval;
            case TOKEN_NE:      return lval != rval;
            case TOKEN_LT:      return lval < rval;
            case TOKEN_GT:      return lval > rval;
            case TOKEN_LE:      return lval <= rval;
            case TOKEN_GE:      return lval >= rval;
            default:            return false;
        }
    }

    // TEXT comparisons
    if (left->type == TYPE_TEXT) {
        if (!left->data.text_value || !right->data.text_value) {
            return false;
        }

        int cmp = strcmp(left->data.text_value, right->data.text_value);

        switch (operator) {
            case TOKEN_EQUALS:  return cmp == 0;
            case TOKEN_NE:      return cmp != 0;
            case TOKEN_LT:      return cmp < 0;
            case TOKEN_GT:      return cmp > 0;
            case TOKEN_LE:      return cmp <= 0;
            case TOKEN_GE:      return cmp >= 0;
            default:            return false;
        }
    }

    return false;
}

/* ============================================================
 * Condition Evaluation
 * ============================================================ */

/**
 * Evaluate CONDITION node (binary comparison).
 *
 * Evaluates both operands and compares them using the operator.
 *
 * @param cond    Condition node
 * @param row     Row to evaluate against
 * @param schema  Schema for column lookup
 * @return        true if condition matches, false otherwise
 */
static bool evaluate_condition(ConditionNode* cond, const Row* row, const TableSchema* schema) {
    if (!cond) {
        return false;
    }

    // Evaluate operands
    Value* left_value = evaluate_operand(cond->left_operand, row, schema);
    if (!left_value) {
        return false;
    }

    Value* right_value = evaluate_operand(cond->right_operand, row, schema);
    if (!right_value) {
        return false;
    }

    // Compare
    return compare_values(left_value, cond->operator, right_value);
}

/* ============================================================
 * Logical Operator Evaluation
 * ============================================================ */

/**
 * Evaluate LOGICAL_OP node (AND/OR with short-circuit).
 *
 * Supports both English (AND, OR) and Korean (그리고, 또는) operators.
 * Implements short-circuit evaluation for efficiency:
 * - AND: returns false immediately if left is false
 * - OR: returns true immediately if left is true
 *
 * @param logical  Logical operator node
 * @param row      Row to evaluate against
 * @param schema   Schema for column lookup
 * @return         true if logical expression matches, false otherwise
 */
static bool evaluate_logical_op(LogicalOpNode* logical, const Row* row, const TableSchema* schema) {
    if (!logical) {
        return false;
    }

    TokenType op = logical->operator;

    // Handle AND (English and Korean)
    if (op == TOKEN_AND || op == TOKEN_그리고) {
        // Short-circuit: if left is false, return false
        bool left_result = where_evaluate(logical->left_condition, row, schema);
        if (!left_result) {
            return false;
        }

        // Left is true, check right
        return where_evaluate(logical->right_condition, row, schema);
    }

    // Handle OR (English and Korean)
    if (op == TOKEN_OR || op == TOKEN_또는) {
        // Short-circuit: if left is true, return true
        bool left_result = where_evaluate(logical->left_condition, row, schema);
        if (left_result) {
            return true;
        }

        // Left is false, check right
        return where_evaluate(logical->right_condition, row, schema);
    }

    return false;
}
