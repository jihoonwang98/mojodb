#ifndef WHERE_EVALUATOR_H
#define WHERE_EVALUATOR_H

#include "common.h"
#include "ast.h"
#include "row.h"
#include "schema.h"

/**
 * Evaluate WHERE clause expression against a row.
 *
 * Recursively evaluates WHERE AST:
 * - AST_IDENTIFIER: Get column value from row
 * - AST_LITERAL: Return literal value
 * - AST_CONDITION: Compare operands with operator
 * - AST_LOGICAL_OP: Combine conditions with AND/OR
 *
 * @param where_expr  WHERE AST (NULL = no filter, returns true)
 * @param row         Row to evaluate against
 * @param schema      Table schema for column lookup
 * @return            true if row matches, false otherwise
 */
bool where_evaluate(ASTNode* where_expr, const Row* row, const TableSchema* schema);

#endif /* WHERE_EVALUATOR_H */
