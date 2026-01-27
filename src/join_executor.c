#define _POSIX_C_SOURCE 200809L
#include "join_executor.h"
#include "btree.h"
#include "row.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================
 * Forward Declarations (P4.6)
 * ============================================================ */
static bool evaluate_join_condition(ConditionNode* cond,
    const Row* left_row, const TableSchema* left_schema,
    const Row* right_row, const TableSchema* right_schema);
static bool evaluate_join_logical_op(LogicalOpNode* logical,
    const Row* left_row, const TableSchema* left_schema,
    const Row* right_row, const TableSchema* right_schema);
static Value* evaluate_join_operand(ASTNode* operand,
    const Row* left_row, const TableSchema* left_schema,
    const Row* right_row, const TableSchema* right_schema);
static Value* evaluate_qualified_identifier(QualifiedIdentifierNode* qual,
    const Row* left_row, const TableSchema* left_schema,
    const Row* right_row, const TableSchema* right_schema);
static Value* evaluate_unqualified_identifier(IdentifierNode* id,
    const Row* left_row, const TableSchema* left_schema,
    const Row* right_row, const TableSchema* right_schema);
static bool compare_values(Value* left, TokenType operator, Value* right);

/* ============================================================
 * Value Comparison (P4.6 - copied from where_evaluator.c)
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
 * Identifier Resolution (P4.6)
 * ============================================================ */

/**
 * Resolve qualified identifier (table.column) in JOIN context.
 *
 * Checks table_name against left_schema and right_schema,
 * then finds the column in the matching table's row.
 *
 * @return Borrowed pointer to Value in row, or NULL if not found
 */
static Value* evaluate_qualified_identifier(
    QualifiedIdentifierNode* qual,
    const Row* left_row,
    const TableSchema* left_schema,
    const Row* right_row,
    const TableSchema* right_schema
) {
    if (!qual || !qual->column_name) {
        return NULL;
    }

    // Check left table
    if (qual->table_name && left_schema->table_name &&
        strcmp(qual->table_name, left_schema->table_name) == 0) {

        int col_index = schema_find_column_index(left_schema, qual->column_name);
        if (col_index < 0) {
            return NULL;  // Column not found in left table
        }
        return &left_row->values[col_index];
    }

    // Check right table
    if (qual->table_name && right_schema->table_name &&
        strcmp(qual->table_name, right_schema->table_name) == 0) {

        int col_index = schema_find_column_index(right_schema, qual->column_name);
        if (col_index < 0) {
            return NULL;  // Column not found in right table
        }
        return &right_row->values[col_index];
    }

    // Table not found
    return NULL;
}

/**
 * Resolve unqualified identifier in JOIN context.
 *
 * Left-precedence: try left table first, then right.
 *
 * @return Borrowed pointer to Value in row, or NULL if not found
 */
static Value* evaluate_unqualified_identifier(
    IdentifierNode* id,
    const Row* left_row,
    const TableSchema* left_schema,
    const Row* right_row,
    const TableSchema* right_schema
) {
    if (!id || !id->name) {
        return NULL;
    }

    // Try left table first
    int col_index = schema_find_column_index(left_schema, id->name);
    if (col_index >= 0) {
        return &left_row->values[col_index];
    }

    // Try right table
    col_index = schema_find_column_index(right_schema, id->name);
    if (col_index >= 0) {
        return &right_row->values[col_index];
    }

    // Column not found in either table
    return NULL;
}

/* ============================================================
 * Operand Evaluation (P4.6)
 * ============================================================ */

/**
 * Extract Value* from operand in JOIN context (borrowed reference).
 *
 * Dispatches based on operand type:
 * - AST_QUALIFIED_IDENTIFIER: resolve table.column
 * - AST_IDENTIFIER: resolve column (left-precedence)
 * - AST_LITERAL: return literal value
 *
 * @return Borrowed pointer to Value, or NULL on error
 */
static Value* evaluate_join_operand(
    ASTNode* operand,
    const Row* left_row,
    const TableSchema* left_schema,
    const Row* right_row,
    const TableSchema* right_schema
) {
    if (!operand) {
        return NULL;
    }

    switch (operand->type) {
        case AST_QUALIFIED_IDENTIFIER:
            return evaluate_qualified_identifier(
                (QualifiedIdentifierNode*)operand,
                left_row, left_schema,
                right_row, right_schema
            );

        case AST_IDENTIFIER:
            return evaluate_unqualified_identifier(
                (IdentifierNode*)operand,
                left_row, left_schema,
                right_row, right_schema
            );

        case AST_LITERAL:
            return ((LiteralNode*)operand)->value;

        default:
            return NULL;
    }
}

/* ============================================================
 * Condition Evaluation (P4.6)
 * ============================================================ */

/**
 * Evaluate AST_CONDITION node in JOIN context.
 *
 * Evaluates both operands and compares them using the operator.
 *
 * @return true if condition matches, false otherwise
 */
static bool evaluate_join_condition(
    ConditionNode* cond,
    const Row* left_row,
    const TableSchema* left_schema,
    const Row* right_row,
    const TableSchema* right_schema
) {
    if (!cond) {
        return false;
    }

    // Evaluate left operand
    Value* left_value = evaluate_join_operand(
        cond->left_operand,
        left_row, left_schema,
        right_row, right_schema
    );
    if (!left_value) {
        return false;
    }

    // Evaluate right operand
    Value* right_value = evaluate_join_operand(
        cond->right_operand,
        left_row, left_schema,
        right_row, right_schema
    );
    if (!right_value) {
        return false;
    }

    // Compare values
    return compare_values(left_value, cond->operator, right_value);
}

/* ============================================================
 * Logical Operator Evaluation (P4.6)
 * ============================================================ */

/**
 * Evaluate AST_LOGICAL_OP node in JOIN context (AND, OR).
 *
 * Implements short-circuit evaluation:
 * - AND: returns false immediately if left is false
 * - OR: returns true immediately if left is true
 *
 * @return true if logical expression matches, false otherwise
 */
static bool evaluate_join_logical_op(
    LogicalOpNode* logical,
    const Row* left_row,
    const TableSchema* left_schema,
    const Row* right_row,
    const TableSchema* right_schema
) {
    if (!logical) {
        return false;
    }

    TokenType op = logical->operator;

    // Handle AND (English and Korean)
    if (op == TOKEN_AND || op == TOKEN_그리고) {
        // Short-circuit: if left is false, return false
        bool left_result = evaluate_join_on_condition(
            logical->left_condition,
            left_row, left_schema,
            right_row, right_schema
        );
        if (!left_result) {
            return false;
        }

        // Left is true, check right
        return evaluate_join_on_condition(
            logical->right_condition,
            left_row, left_schema,
            right_row, right_schema
        );
    }

    // Handle OR (English and Korean)
    if (op == TOKEN_OR || op == TOKEN_또는) {
        // Short-circuit: if left is true, return true
        bool left_result = evaluate_join_on_condition(
            logical->left_condition,
            left_row, left_schema,
            right_row, right_schema
        );
        if (left_result) {
            return true;
        }

        // Left is false, check right
        return evaluate_join_on_condition(
            logical->right_condition,
            left_row, left_schema,
            right_row, right_schema
        );
    }

    return false;
}

/* ============================================================
 * Column Resolution (P4.7)
 * ============================================================ */

/**
 * P4.7: Resolve column name to index in joined columns array.
 *
 * Supports:
 * - Qualified: "table.column" → exact match
 * - Unqualified: "column" → left-precedence (try left table first)
 *
 * @param column_name Column to find (may be qualified or unqualified)
 * @param joined_columns Array of qualified column names ["table.column", ...]
 * @param column_count Size of joined_columns array
 * @param left_schema Left table schema (for unqualified resolution)
 * @param right_schema Right table schema (for unqualified resolution)
 * @return Column index if found, -1 otherwise
 */
int resolve_join_column_index(
    const char* column_name,
    char** joined_columns,
    size_t column_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
) {
    if (!column_name || !joined_columns) {
        return -1;
    }

    // Check if column_name contains '.' (qualified)
    const char* dot = strchr(column_name, '.');

    if (dot) {
        // Qualified: "table.column" - exact match
        for (size_t i = 0; i < column_count; i++) {
            if (strcmp(joined_columns[i], column_name) == 0) {
                return (int)i;
            }
        }
        return -1;  // Not found
    }

    // Unqualified: "column" - try left table first (left-precedence)

    // Try left table: "left_table.column"
    char qualified_name[256];
    snprintf(qualified_name, sizeof(qualified_name), "%s.%s",
             left_schema->table_name, column_name);

    for (size_t i = 0; i < column_count; i++) {
        if (strcmp(joined_columns[i], qualified_name) == 0) {
            return (int)i;
        }
    }

    // Try right table: "right_table.column"
    snprintf(qualified_name, sizeof(qualified_name), "%s.%s",
             right_schema->table_name, column_name);

    for (size_t i = 0; i < column_count; i++) {
        if (strcmp(joined_columns[i], qualified_name) == 0) {
            return (int)i;
        }
    }

    return -1;  // Not found in either table
}

/**
 * P4.7: Clone a ResultSet (deep copy).
 *
 * Used for SELECT * (no projection needed).
 *
 * @param original Original ResultSet
 * @return Cloned ResultSet (deep copy), or NULL on error
 */
static ResultSet* result_set_clone(ResultSet* original) {
    if (!original) {
        return NULL;
    }

    // Copy column names
    char** cloned_names = malloc(original->column_count * sizeof(char*));
    for (size_t i = 0; i < original->column_count; i++) {
        cloned_names[i] = strdup(original->column_names[i]);
    }

    // Create new ResultSet
    ResultSet* cloned = result_set_create((const char**)cloned_names, original->column_count);

    // Free the original cloned_names array (result_set_create made its own copies)
    for (size_t i = 0; i < original->column_count; i++) {
        free(cloned_names[i]);
    }
    free(cloned_names);

    // Allocate rows array
    if (original->row_count > 0) {
        cloned->rows = malloc(original->row_count * sizeof(Value**));
    }

    // Copy all rows
    for (size_t row_idx = 0; row_idx < original->row_count; row_idx++) {
        Value** original_row = original->rows[row_idx];
        Value** cloned_row = malloc(original->column_count * sizeof(Value*));

        for (size_t col_idx = 0; col_idx < original->column_count; col_idx++) {
            Value* orig_val = original_row[col_idx];

            // Deep copy value
            if (orig_val->type == TYPE_INTEGER) {
                cloned_row[col_idx] = value_create_integer(orig_val->data.integer_value);
            } else if (orig_val->type == TYPE_TEXT) {
                cloned_row[col_idx] = value_create_text(orig_val->data.text_value);
            }
        }

        cloned->rows[cloned->row_count] = cloned_row;
        cloned->row_count++;
    }

    return cloned;
}

/**
 * P4.7: Apply column projection to JOIN result.
 *
 * Filters full JOIN result to only include requested columns.
 * Creates a new ResultSet with deep-copied values.
 *
 * @param full_result Full JOIN result (all columns)
 * @param requested_columns Array of column names to include (may be qualified or unqualified)
 * @param requested_count Number of requested columns (0 = SELECT *)
 * @param left_schema Left table schema (for column resolution)
 * @param right_schema Right table schema (for column resolution)
 * @return New ResultSet with only requested columns, or NULL on error
 */
ResultSet* apply_column_projection(
    ResultSet* full_result,
    char** requested_columns,
    size_t requested_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
) {
    if (!full_result) {
        return NULL;
    }

    // SELECT * (no projection)
    if (!requested_columns || requested_count == 0) {
        // Return copy of full result (no filtering)
        return result_set_clone(full_result);
    }

    // Step 1: Resolve column names to indices
    int* column_indices = malloc(requested_count * sizeof(int));
    char** projected_names = malloc(requested_count * sizeof(char*));

    for (size_t i = 0; i < requested_count; i++) {
        // Resolve column name to index
        int index = resolve_join_column_index(
            requested_columns[i],
            full_result->column_names,
            full_result->column_count,
            left_schema,
            right_schema
        );

        if (index < 0) {
            // Column not found - error
            free(column_indices);
            for (size_t j = 0; j < i; j++) {
                free(projected_names[j]);
            }
            free(projected_names);
            return NULL;
        }

        column_indices[i] = index;

        // Use qualified name from full_result (already qualified)
        projected_names[i] = strdup(full_result->column_names[index]);
    }

    // Step 2: Create new ResultSet with projected columns
    ResultSet* projected = result_set_create((const char**)projected_names, requested_count);

    // Free the original projected_names array (result_set_create made its own copies)
    for (size_t i = 0; i < requested_count; i++) {
        free(projected_names[i]);
    }
    free(projected_names);

    // Allocate rows array
    if (full_result->row_count > 0) {
        projected->rows = malloc(full_result->row_count * sizeof(Value**));
    }

    // Step 3: Copy rows with only requested columns
    for (size_t row_idx = 0; row_idx < full_result->row_count; row_idx++) {
        Value** full_row = full_result->rows[row_idx];
        Value** projected_row = malloc(requested_count * sizeof(Value*));

        // Copy requested values
        for (size_t col_idx = 0; col_idx < requested_count; col_idx++) {
            int source_index = column_indices[col_idx];
            Value* source_value = full_row[source_index];

            // Deep copy value
            if (source_value->type == TYPE_INTEGER) {
                projected_row[col_idx] = value_create_integer(source_value->data.integer_value);
            } else if (source_value->type == TYPE_TEXT) {
                projected_row[col_idx] = value_create_text(source_value->data.text_value);
            }
        }

        // Add projected row to ResultSet
        projected->rows[projected->row_count] = projected_row;
        projected->row_count++;
    }

    // Cleanup
    free(column_indices);

    return projected;
}

/* ============================================================
 * Public API (P4.6)
 * ============================================================ */

/**
 * P4.6: JOIN ON 조건 평가
 *
 * AST 노드를 재귀적으로 평가하여 두 row가 JOIN 조건을 만족하는지 확인한다.
 *
 * Dispatches to appropriate evaluator based on AST node type:
 * - AST_CONDITION: Binary comparison (left OP right)
 * - AST_LOGICAL_OP: Logical operation (AND, OR)
 *
 * @param on_condition  ON clause AST (NULL = cartesian product)
 * @param left_row      Left table row
 * @param left_schema   Left table schema
 * @param right_row     Right table row
 * @param right_schema  Right table schema
 * @return              true if rows satisfy condition, false otherwise
 */
bool evaluate_join_on_condition(
    ASTNode* on_condition,
    const Row* left_row,
    const TableSchema* left_schema,
    const Row* right_row,
    const TableSchema* right_schema
) {
    // NULL 조건 = cartesian product
    if (!on_condition) {
        return true;
    }

    // NULL check for rows/schemas
    if (!left_row || !left_schema || !right_row || !right_schema) {
        return false;
    }

    // Dispatch based on node type
    switch (on_condition->type) {
        case AST_CONDITION:
            return evaluate_join_condition(
                (ConditionNode*)on_condition,
                left_row, left_schema,
                right_row, right_schema
            );

        case AST_LOGICAL_OP:
            return evaluate_join_logical_op(
                (LogicalOpNode*)on_condition,
                left_row, left_schema,
                right_row, right_schema
            );

        default:
            return false;  // Unknown node type
    }
}

/**
 * 두 row를 결합한 새 row 생성
 *
 * 왼쪽 테이블의 모든 컬럼 + 오른쪽 테이블의 모든 컬럼을
 * 순서대로 연결한 새 row를 생성한다.
 */
Row* create_joined_row(
    const Row* left_row,
    const TableSchema* left_schema,
    const Row* right_row,
    const TableSchema* right_schema
) {
    if (!left_row || !left_schema || !right_row || !right_schema) {
        return NULL;
    }

    size_t total_columns = left_schema->column_count + right_schema->column_count;
    Row* joined = row_create(total_columns);

    if (!joined) {
        return NULL;
    }

    // 왼쪽 테이블 값 복사 (deep copy)
    for (size_t i = 0; i < left_schema->column_count; i++) {
        Value* val = &left_row->values[i];
        Value* copy;

        if (val->type == TYPE_INTEGER) {
            copy = value_create_integer(val->data.integer_value);
        } else if (val->type == TYPE_TEXT) {
            copy = value_create_text(val->data.text_value);
        } else {
            copy = value_create_integer(0);  // Fallback
        }

        row_set_value(joined, i, copy);
    }

    // 오른쪽 테이블 값 복사 (deep copy)
    size_t offset = left_schema->column_count;
    for (size_t i = 0; i < right_schema->column_count; i++) {
        Value* val = &right_row->values[i];
        Value* copy;

        if (val->type == TYPE_INTEGER) {
            copy = value_create_integer(val->data.integer_value);
        } else if (val->type == TYPE_TEXT) {
            copy = value_create_text(val->data.text_value);
        } else {
            copy = value_create_integer(0);  // Fallback
        }

        row_set_value(joined, offset + i, copy);
    }

    return joined;
}

/**
 * JOIN된 결과의 컬럼명 생성
 *
 * 모든 컬럼에 "tablename.columnname" 형식으로 prefix를 추가한다.
 */
char** create_joined_column_names(
    const TableSchema* left_schema,
    const TableSchema* right_schema,
    size_t* out_count
) {
    if (!left_schema || !right_schema || !out_count) {
        return NULL;
    }

    size_t total = left_schema->column_count + right_schema->column_count;
    *out_count = total;

    char** names = malloc(total * sizeof(char*));
    if (!names) {
        return NULL;
    }

    // 왼쪽 테이블 컬럼명: "tablename.columnname"
    for (size_t i = 0; i < left_schema->column_count; i++) {
        size_t len = strlen(left_schema->table_name) +
                     strlen(left_schema->columns[i].name) + 2;  // "." + null
        names[i] = malloc(len);
        if (names[i]) {
            snprintf(names[i], len, "%s.%s",
                    left_schema->table_name,
                    left_schema->columns[i].name);
        }
    }

    // 오른쪽 테이블 컬럼명: "tablename.columnname"
    size_t offset = left_schema->column_count;
    for (size_t i = 0; i < right_schema->column_count; i++) {
        size_t len = strlen(right_schema->table_name) +
                     strlen(right_schema->columns[i].name) + 2;
        names[offset + i] = malloc(len);
        if (names[offset + i]) {
            snprintf(names[offset + i], len, "%s.%s",
                    right_schema->table_name,
                    right_schema->columns[i].name);
        }
    }

    return names;
}

/**
 * 컬럼명 배열 메모리 해제
 */
void free_column_names(char** names, size_t count) {
    if (!names) {
        return;
    }

    for (size_t i = 0; i < count; i++) {
        free(names[i]);
    }
    free(names);
}

/* ============================================================
 * P4.8: WHERE Filtering in JOIN Context
 * ============================================================ */

/**
 * P4.8: Forward declarations for WHERE evaluation
 */
static bool evaluate_where_in_join_context(
    ASTNode* where_expr,
    Value** row_values,
    char** column_names,
    size_t column_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
);

static bool evaluate_where_condition_join(
    ConditionNode* cond,
    Value** row_values,
    char** column_names,
    size_t column_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
);

static bool evaluate_where_logical_op_join(
    LogicalOpNode* logical,
    Value** row_values,
    char** column_names,
    size_t column_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
);

static Value* resolve_where_operand_in_join(
    ASTNode* operand,
    Value** row_values,
    char** column_names,
    size_t column_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
);

/**
 * P4.8: Resolve operand to Value* in JOIN context (for WHERE clause).
 *
 * Similar to evaluate_join_operand(), but works with ResultSet row (array + column_names)
 * instead of separate Row objects.
 *
 * @return Borrowed pointer to Value in row_values array, or NULL on error
 */
static Value* resolve_where_operand_in_join(
    ASTNode* operand,
    Value** row_values,
    char** column_names,
    size_t column_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
) {
    if (!operand) {
        return NULL;
    }

    switch (operand->type) {
        case AST_QUALIFIED_IDENTIFIER: {
            // Qualified: "table.column"
            QualifiedIdentifierNode* qual = (QualifiedIdentifierNode*)operand;

            // Build qualified name
            char qualified_name[256];
            snprintf(qualified_name, sizeof(qualified_name), "%s.%s",
                    qual->table_name, qual->column_name);

            // Find in column_names array
            for (size_t i = 0; i < column_count; i++) {
                if (strcmp(column_names[i], qualified_name) == 0) {
                    return row_values[i];
                }
            }
            return NULL;  // Column not found
        }

        case AST_IDENTIFIER: {
            // Unqualified: "column" - use left-precedence
            IdentifierNode* id = (IdentifierNode*)operand;

            // Use resolve_join_column_index for unqualified resolution
            int index = resolve_join_column_index(
                id->name,
                column_names,
                column_count,
                left_schema,
                right_schema
            );

            if (index >= 0) {
                return row_values[index];
            }
            return NULL;  // Column not found
        }

        case AST_LITERAL:
            return ((LiteralNode*)operand)->value;

        default:
            return NULL;
    }
}

/**
 * P4.8: Evaluate CONDITION node in JOIN context (for WHERE clause).
 *
 * Evaluates both operands and compares them.
 *
 * @return true if condition matches, false otherwise
 */
static bool evaluate_where_condition_join(
    ConditionNode* cond,
    Value** row_values,
    char** column_names,
    size_t column_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
) {
    if (!cond) {
        return false;
    }

    // Evaluate left operand
    Value* left_value = resolve_where_operand_in_join(
        cond->left_operand,
        row_values,
        column_names,
        column_count,
        left_schema,
        right_schema
    );
    if (!left_value) {
        return false;
    }

    // Evaluate right operand
    Value* right_value = resolve_where_operand_in_join(
        cond->right_operand,
        row_values,
        column_names,
        column_count,
        left_schema,
        right_schema
    );
    if (!right_value) {
        return false;
    }

    // Compare values
    return compare_values(left_value, cond->operator, right_value);
}

/**
 * P4.8: Evaluate LOGICAL_OP node in JOIN context (for WHERE clause).
 *
 * Implements short-circuit evaluation for AND/OR.
 *
 * @return true if logical expression matches, false otherwise
 */
static bool evaluate_where_logical_op_join(
    LogicalOpNode* logical,
    Value** row_values,
    char** column_names,
    size_t column_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
) {
    if (!logical) {
        return false;
    }

    TokenType op = logical->operator;

    // Handle AND (English and Korean)
    if (op == TOKEN_AND || op == TOKEN_그리고) {
        // Short-circuit: if left is false, return false
        bool left_result = evaluate_where_in_join_context(
            logical->left_condition,
            row_values,
            column_names,
            column_count,
            left_schema,
            right_schema
        );
        if (!left_result) {
            return false;
        }

        // Left is true, check right
        return evaluate_where_in_join_context(
            logical->right_condition,
            row_values,
            column_names,
            column_count,
            left_schema,
            right_schema
        );
    }

    // Handle OR (English and Korean)
    if (op == TOKEN_OR || op == TOKEN_또는) {
        // Short-circuit: if left is true, return true
        bool left_result = evaluate_where_in_join_context(
            logical->left_condition,
            row_values,
            column_names,
            column_count,
            left_schema,
            right_schema
        );
        if (left_result) {
            return true;
        }

        // Left is false, check right
        return evaluate_where_in_join_context(
            logical->right_condition,
            row_values,
            column_names,
            column_count,
            left_schema,
            right_schema
        );
    }

    return false;
}

/**
 * P4.8: Evaluate WHERE expression in JOIN context.
 *
 * Dispatches to appropriate evaluator based on AST node type.
 *
 * @return true if row satisfies WHERE condition, false otherwise
 */
static bool evaluate_where_in_join_context(
    ASTNode* where_expr,
    Value** row_values,
    char** column_names,
    size_t column_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
) {
    if (!where_expr) {
        return true;  // No WHERE clause = all rows match
    }

    switch (where_expr->type) {
        case AST_CONDITION:
            return evaluate_where_condition_join(
                (ConditionNode*)where_expr,
                row_values,
                column_names,
                column_count,
                left_schema,
                right_schema
            );

        case AST_LOGICAL_OP:
            return evaluate_where_logical_op_join(
                (LogicalOpNode*)where_expr,
                row_values,
                column_names,
                column_count,
                left_schema,
                right_schema
            );

        default:
            return false;  // Unknown node type
    }
}

/**
 * P4.8: Filter JOIN result by WHERE clause.
 *
 * Applies WHERE clause filtering to a JOIN result.
 * Creates a new ResultSet containing only rows that satisfy the WHERE condition.
 *
 * @param joined_result Full JOIN result to filter
 * @param where_expr WHERE clause AST node (NULL = no filtering, returns clone)
 * @param left_schema Left table schema (for column resolution)
 * @param right_schema Right table schema (for column resolution)
 * @return New ResultSet with filtered rows, or NULL on error
 */
ResultSet* filter_join_result_where(
    ResultSet* joined_result,
    ASTNode* where_expr,
    const TableSchema* left_schema,
    const TableSchema* right_schema
) {
    if (!joined_result) {
        return NULL;
    }

    // NULL WHERE → return clone (no filtering)
    if (!where_expr) {
        return result_set_clone(joined_result);
    }

    // Create new ResultSet with same columns
    ResultSet* filtered = result_set_create(
        (const char**)joined_result->column_names,
        joined_result->column_count
    );

    if (!filtered) {
        return NULL;
    }

    // Allocate rows array
    if (joined_result->row_count > 0) {
        filtered->rows = malloc(joined_result->row_count * sizeof(Value**));
    }

    // Iterate each row and evaluate WHERE condition
    for (size_t i = 0; i < joined_result->row_count; i++) {
        Value** row_values = joined_result->rows[i];

        // Evaluate WHERE condition
        bool matches = evaluate_where_in_join_context(
            where_expr,
            row_values,
            joined_result->column_names,
            joined_result->column_count,
            left_schema,
            right_schema
        );

        if (matches) {
            // Deep copy row to filtered result
            Value** filtered_row = malloc(joined_result->column_count * sizeof(Value*));

            for (size_t col = 0; col < joined_result->column_count; col++) {
                Value* src = row_values[col];

                // Deep copy value
                if (src->type == TYPE_INTEGER) {
                    filtered_row[col] = value_create_integer(src->data.integer_value);
                } else if (src->type == TYPE_TEXT) {
                    filtered_row[col] = value_create_text(src->data.text_value);
                } else {
                    // Fallback for unexpected types
                    filtered_row[col] = value_create_integer(0);
                }
            }

            filtered->rows[filtered->row_count] = filtered_row;
            filtered->row_count++;
        }
    }

    return filtered;
}

/**
 * Nested Loop Join 알고리즘 실행
 *
 * 알고리즘:
 * 1. 왼쪽 테이블의 각 row에 대해 (outer loop)
 * 2.   오른쪽 테이블의 각 row와 결합 (inner loop)
 * 3.     ON 조건을 평가
 * 4.     조건이 true면 joined row를 결과에 추가
 *
 * 복잡도: O(n × m)
 * - n: 왼쪽 테이블 row 수
 * - m: 오른쪽 테이블 row 수
 */
ResultSet* execute_nested_loop_join(JoinContext* context) {
    if (!context || !context->left_table || !context->right_table || !context->pager) {
        return NULL;
    }

    TableSchema* left_schema = context->left_table->schema;
    TableSchema* right_schema = context->right_table->schema;

    // 1. 조인된 컬럼명 생성
    size_t column_count;
    char** column_names = create_joined_column_names(
        left_schema,
        right_schema,
        &column_count
    );

    if (!column_names) {
        return NULL;
    }

    // 2. ResultSet 생성
    ResultSet* result = result_set_create((const char**)column_names, column_count);
    free_column_names(column_names, column_count);

    if (!result) {
        return NULL;
    }

    // 3. BTree 구조체 준비
    BTree left_btree = {context->pager, context->left_table->root_page};
    BTree right_btree = {context->pager, context->right_table->root_page};

    // 4. 왼쪽 테이블 커서 생성 (outer loop)
    Cursor* left_cursor;
    if (cursor_create(&left_btree, &left_cursor) != 0) {
        result_set_free(result);
        return NULL;
    }

    // 5. OUTER LOOP - 왼쪽 테이블 순회
    while (!cursor_at_end(left_cursor)) {
        // 왼쪽 row 가져오기
        u8* left_payload;
        u32 left_size;
        if (cursor_get_value(left_cursor, &left_payload, &left_size) != 0) {
            cursor_advance(left_cursor);
            continue;
        }

        Row* left_row = row_deserialize(left_payload, left_schema);
        free(left_payload);  // ⚠️ 중요: cursor payload는 즉시 해제

        if (!left_row) {
            cursor_advance(left_cursor);
            continue;
        }

        // 6. 오른쪽 테이블 커서 생성 (inner loop)
        Cursor* right_cursor;
        if (cursor_create(&right_btree, &right_cursor) != 0) {
            row_free(left_row);
            cursor_advance(left_cursor);
            continue;
        }

        // 7. INNER LOOP - 오른쪽 테이블 순회
        while (!cursor_at_end(right_cursor)) {
            // 오른쪽 row 가져오기
            u8* right_payload;
            u32 right_size;
            if (cursor_get_value(right_cursor, &right_payload, &right_size) != 0) {
                cursor_advance(right_cursor);
                continue;
            }

            Row* right_row = row_deserialize(right_payload, right_schema);
            free(right_payload);  // ⚠️ 중요: cursor payload는 즉시 해제

            if (!right_row) {
                cursor_advance(right_cursor);
                continue;
            }

            // 8. ON 조건 평가 (P4.5: stub - 항상 true)
            bool condition_satisfied = evaluate_join_on_condition(
                context->on_condition,
                left_row, left_schema,
                right_row, right_schema
            );

            if (condition_satisfied) {
                // 9. Joined row 생성
                Row* joined_row = create_joined_row(
                    left_row, left_schema,
                    right_row, right_schema
                );

                if (joined_row) {
                    // 10. ResultSet에 추가
                    result_set_add_row(result, joined_row->values);
                    row_free(joined_row);
                }
            }

            row_free(right_row);
            cursor_advance(right_cursor);
        }

        // Inner loop 종료 - 오른쪽 커서 닫기
        cursor_close(right_cursor);

        row_free(left_row);
        cursor_advance(left_cursor);
    }

    // 11. Outer loop 종료 - 왼쪽 커서 닫기
    cursor_close(left_cursor);

    return result;
}
