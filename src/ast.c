#define _POSIX_C_SOURCE 200809L
#include "../include/ast.h"
#include <stdlib.h>
#include <string.h>

/* ============================================================
 * Value Functions
 * ============================================================ */

Value* value_create_integer(i64 value) {
    Value* val = malloc(sizeof(Value));
    if (!val) return NULL;

    val->type = TYPE_INTEGER;
    val->data.integer_value = value;
    return val;
}

Value* value_create_text(const char* text) {
    if (!text) return NULL;

    Value* val = malloc(sizeof(Value));
    if (!val) return NULL;

    val->type = TYPE_TEXT;
    val->data.text_value = strdup(text);
    if (!val->data.text_value) {
        free(val);
        return NULL;
    }

    return val;
}

void value_free(Value* value) {
    if (!value) return;

    if (value->type == TYPE_TEXT && value->data.text_value) {
        free(value->data.text_value);
    }

    free(value);
}

/* ============================================================
 * ColumnDef Functions
 * ============================================================ */

ColumnDef* column_def_create(const char* name, DataType type, bool is_primary_key) {
    if (!name) return NULL;

    ColumnDef* col = malloc(sizeof(ColumnDef));
    if (!col) return NULL;

    col->column_name = strdup(name);
    if (!col->column_name) {
        free(col);
        return NULL;
    }

    col->type = type;
    col->is_primary_key = is_primary_key;

    return col;
}

void column_def_free(ColumnDef* col) {
    if (!col) return;

    if (col->column_name) {
        free(col->column_name);
    }

    free(col);
}

/* ============================================================
 * WhereClause Functions
 * ============================================================ */

WhereClause* where_clause_create(const char* column_name, TokenType operator, Value* value) {
    if (!column_name || !value) return NULL;

    WhereClause* where = malloc(sizeof(WhereClause));
    if (!where) {
        value_free(value);
        return NULL;
    }

    where->column_name = strdup(column_name);
    if (!where->column_name) {
        free(where);
        value_free(value);
        return NULL;
    }

    where->operator = operator;
    where->value = value;  // Transfer ownership

    return where;
}

void where_clause_free(WhereClause* where) {
    if (!where) return;

    if (where->column_name) {
        free(where->column_name);
    }

    if (where->value) {
        value_free(where->value);
    }

    free(where);
}

/* ============================================================
 * WHERE Expression Node Functions
 * ============================================================ */

IdentifierNode* identifier_node_create(const char* name) {
    // NULL check
    if (!name) return NULL;

    // Allocate node
    IdentifierNode* node = malloc(sizeof(IdentifierNode));
    if (!node) return NULL;

    // Set type
    node->type = AST_IDENTIFIER;

    // Copy string
    node->name = strdup(name);
    if (!node->name) {
        free(node);
        return NULL;
    }

    return node;
}

LiteralNode* literal_node_create(Value* value) {
    // NULL check
    if (!value) return NULL;

    // Allocate node
    LiteralNode* node = malloc(sizeof(LiteralNode));
    if (!node) {
        value_free(value);  // Clean up on error
        return NULL;
    }

    // Set type
    node->type = AST_LITERAL;

    // Transfer ownership
    node->value = value;

    return node;
}

ConditionNode* condition_node_create(ASTNode* left_operand,
                                      TokenType operator,
                                      ASTNode* right_operand) {
    // NULL checks
    if (!left_operand || !right_operand) {
        if (left_operand) ast_free(left_operand);
        if (right_operand) ast_free(right_operand);
        return NULL;
    }

    // Allocate node
    ConditionNode* node = malloc(sizeof(ConditionNode));
    if (!node) {
        ast_free(left_operand);
        ast_free(right_operand);
        return NULL;
    }

    // Set fields
    node->type = AST_CONDITION;
    node->left_operand = left_operand;
    node->operator = operator;
    node->right_operand = right_operand;

    return node;
}

LogicalOpNode* logical_op_node_create(ASTNode* left_condition,
                                       TokenType operator,
                                       ASTNode* right_condition) {
    // NULL checks
    if (!left_condition || !right_condition) {
        if (left_condition) ast_free(left_condition);
        if (right_condition) ast_free(right_condition);
        return NULL;
    }

    // Allocate node
    LogicalOpNode* node = malloc(sizeof(LogicalOpNode));
    if (!node) {
        ast_free(left_condition);
        ast_free(right_condition);
        return NULL;
    }

    // Set fields
    node->type = AST_LOGICAL_OP;
    node->left_condition = left_condition;
    node->operator = operator;
    node->right_condition = right_condition;

    return node;
}

/* ============================================================
 * JOIN Clause Expression Nodes (P4.2)
 * ============================================================ */

/**
 * Create a qualified identifier node (table.column).
 *
 * @param table_name Table name (NULL for unqualified)
 * @param column_name Column name (required)
 * @return Newly allocated node, or NULL on error
 */
QualifiedIdentifierNode* qualified_identifier_node_create(
    const char* table_name,
    const char* column_name
) {
    if (!column_name) return NULL;

    QualifiedIdentifierNode* node = malloc(sizeof(QualifiedIdentifierNode));
    if (!node) return NULL;

    node->type = AST_QUALIFIED_IDENTIFIER;

    // Table name is optional (NULL = unqualified)
    if (table_name) {
        node->table_name = strdup(table_name);
        if (!node->table_name) {
            free(node);
            return NULL;
        }
    } else {
        node->table_name = NULL;
    }

    // Column name is required
    node->column_name = strdup(column_name);
    if (!node->column_name) {
        if (node->table_name) free(node->table_name);
        free(node);
        return NULL;
    }

    return node;
}

/**
 * Create a JOIN clause node.
 *
 * @param table_name Joined table name (required)
 * @param on_condition ON clause condition (AST expression tree, ownership transferred)
 * @return Newly allocated node, or NULL on error
 */
JoinClauseNode* join_clause_node_create(
    const char* table_name,
    ASTNode* on_condition
) {
    if (!table_name) return NULL;

    JoinClauseNode* node = malloc(sizeof(JoinClauseNode));
    if (!node) {
        // Cleanup on error
        if (on_condition) ast_free(on_condition);
        return NULL;
    }

    node->type = AST_JOIN_CLAUSE;

    node->table_name = strdup(table_name);
    if (!node->table_name) {
        if (on_condition) ast_free(on_condition);
        free(node);
        return NULL;
    }

    node->on_condition = on_condition;  // Ownership transferred
    node->next = NULL;                   // No chaining by default

    return node;
}

/**
 * Append a JOIN clause to the end of a JOIN chain.
 *
 * @param chain Head of JOIN chain (modified in place)
 * @param new_join JOIN clause to append
 * @return Head of chain (for convenience)
 */
JoinClauseNode* join_clause_chain_append(
    JoinClauseNode* chain,
    JoinClauseNode* new_join
) {
    if (!new_join) return chain;
    if (!chain) return new_join;

    // Find end of chain
    JoinClauseNode* current = chain;
    while (current->next) {
        current = current->next;
    }

    // Append
    current->next = new_join;
    return chain;
}

/* ============================================================
 * CreateTableNode Functions
 * ============================================================ */

CreateTableNode* create_table_node_create(const char* table_name,
                                           ColumnDef* columns,
                                           size_t column_count) {
    if (!table_name || !columns) return NULL;

    CreateTableNode* node = malloc(sizeof(CreateTableNode));
    if (!node) {
        // Free columns on error
        for (size_t i = 0; i < column_count; i++) {
            if (columns[i].column_name) {
                free(columns[i].column_name);
            }
        }
        free(columns);
        return NULL;
    }

    node->type = AST_CREATE_TABLE;

    node->table_name = strdup(table_name);
    if (!node->table_name) {
        free(node);
        for (size_t i = 0; i < column_count; i++) {
            if (columns[i].column_name) {
                free(columns[i].column_name);
            }
        }
        free(columns);
        return NULL;
    }

    node->columns = columns;  // Transfer ownership
    node->column_count = column_count;

    return node;
}

/* ============================================================
 * InsertNode Functions
 * ============================================================ */

InsertNode* insert_node_create(const char* table_name,
                                char** columns,
                                size_t column_count,
                                Value** values,
                                size_t value_count) {
    if (!table_name || !values) return NULL;

    InsertNode* node = malloc(sizeof(InsertNode));
    if (!node) {
        // Free values on error
        for (size_t i = 0; i < value_count; i++) {
            value_free(values[i]);
        }
        free(values);

        // Free columns if provided
        if (columns) {
            for (size_t i = 0; i < column_count; i++) {
                free(columns[i]);
            }
            free(columns);
        }
        return NULL;
    }

    node->type = AST_INSERT;

    node->table_name = strdup(table_name);
    if (!node->table_name) {
        free(node);
        for (size_t i = 0; i < value_count; i++) {
            value_free(values[i]);
        }
        free(values);
        if (columns) {
            for (size_t i = 0; i < column_count; i++) {
                free(columns[i]);
            }
            free(columns);
        }
        return NULL;
    }

    node->columns = columns;  // Transfer ownership (may be NULL)
    node->column_count = column_count;
    node->values = values;  // Transfer ownership
    node->value_count = value_count;

    return node;
}

/* ============================================================
 * SelectNode Functions
 * ============================================================ */

SelectNode* select_node_create(char** columns,
                                size_t column_count,
                                const char* table_name,
                                JoinClauseNode* join_clause,
                                ASTNode* where) {
    if (!table_name) return NULL;

    SelectNode* node = malloc(sizeof(SelectNode));
    if (!node) {
        // Free columns if provided
        if (columns) {
            for (size_t i = 0; i < column_count; i++) {
                free(columns[i]);
            }
            free(columns);
        }
        // Free JOIN chain (ast_free handles the chain recursively)
        if (join_clause) {
            ast_free((ASTNode*)join_clause);
        }
        ast_free(where);
        return NULL;
    }

    node->type = AST_SELECT;

    node->table_name = strdup(table_name);
    if (!node->table_name) {
        free(node);
        if (columns) {
            for (size_t i = 0; i < column_count; i++) {
                free(columns[i]);
            }
            free(columns);
        }
        // Free JOIN chain (ast_free handles the chain recursively)
        if (join_clause) {
            ast_free((ASTNode*)join_clause);
        }
        ast_free(where);
        return NULL;
    }

    node->columns = columns;  // Transfer ownership (may be NULL)
    node->column_count = column_count;
    node->join_clause = join_clause;  // Transfer ownership (may be NULL)
    node->where = where;  // Transfer ownership (may be NULL)

    return node;
}

/* ============================================================
 * DropTableNode Functions
 * ============================================================ */

DropTableNode* drop_table_node_create(const char* table_name) {
    if (!table_name) return NULL;

    DropTableNode* node = malloc(sizeof(DropTableNode));
    if (!node) return NULL;

    node->type = AST_DROP_TABLE;

    node->table_name = strdup(table_name);
    if (!node->table_name) {
        free(node);
        return NULL;
    }

    return node;
}

/* ============================================================
 * CreateIndexNode Functions (P5.2)
 * ============================================================ */

CreateIndexNode* create_index_node_create(const char* index_name,
                                          const char* table_name,
                                          const char* column_name,
                                          bool is_unique) {
    if (!index_name || !table_name || !column_name) return NULL;

    CreateIndexNode* node = malloc(sizeof(CreateIndexNode));
    if (!node) return NULL;

    node->type = AST_CREATE_INDEX;
    node->index_name = strdup(index_name);
    node->table_name = strdup(table_name);
    node->column_name = strdup(column_name);
    node->is_unique = is_unique;

    if (!node->index_name || !node->table_name || !node->column_name) {
        free(node->index_name);
        free(node->table_name);
        free(node->column_name);
        free(node);
        return NULL;
    }

    return node;
}

/* ============================================================
 * DropIndexNode Functions (P5.2)
 * ============================================================ */

DropIndexNode* drop_index_node_create(const char* index_name) {
    if (!index_name) return NULL;

    DropIndexNode* node = malloc(sizeof(DropIndexNode));
    if (!node) return NULL;

    node->type = AST_DROP_INDEX;

    node->index_name = strdup(index_name);
    if (!node->index_name) {
        free(node);
        return NULL;
    }

    return node;
}

/* ============================================================
 * UpdateNode Functions
 * ============================================================ */

UpdateNode* update_node_create(const char* table_name,
                                const char* column_name,
                                Value* new_value,
                                ASTNode* where) {
    if (!table_name || !column_name || !new_value) return NULL;

    UpdateNode* node = malloc(sizeof(UpdateNode));
    if (!node) {
        value_free(new_value);
        ast_free(where);
        return NULL;
    }

    node->type = AST_UPDATE;

    node->table_name = strdup(table_name);
    if (!node->table_name) {
        free(node);
        value_free(new_value);
        ast_free(where);
        return NULL;
    }

    node->column_name = strdup(column_name);
    if (!node->column_name) {
        free(node->table_name);
        free(node);
        value_free(new_value);
        ast_free(where);
        return NULL;
    }

    node->new_value = new_value;  // Transfer ownership
    node->where = where;  // Transfer ownership (may be NULL)

    return node;
}

/* ============================================================
 * DeleteNode Functions
 * ============================================================ */

DeleteNode* delete_node_create(const char* table_name,
                                ASTNode* where) {
    if (!table_name) return NULL;

    DeleteNode* node = malloc(sizeof(DeleteNode));
    if (!node) {
        ast_free(where);
        return NULL;
    }

    node->type = AST_DELETE;

    node->table_name = strdup(table_name);
    if (!node->table_name) {
        free(node);
        ast_free(where);
        return NULL;
    }

    node->where = where;  // Transfer ownership (may be NULL)

    return node;
}

/* ============================================================
 * Generic AST Functions
 * ============================================================ */

void ast_free(ASTNode* node) {
    if (!node) return;

    switch (node->type) {
        case AST_CREATE_TABLE: {
            CreateTableNode* ct = (CreateTableNode*)node;
            if (ct->table_name) {
                free(ct->table_name);
            }
            if (ct->columns) {
                for (size_t i = 0; i < ct->column_count; i++) {
                    if (ct->columns[i].column_name) {
                        free(ct->columns[i].column_name);
                    }
                }
                free(ct->columns);
            }
            free(ct);
            break;
        }

        case AST_INSERT: {
            InsertNode* ins = (InsertNode*)node;
            if (ins->table_name) {
                free(ins->table_name);
            }
            if (ins->columns) {
                for (size_t i = 0; i < ins->column_count; i++) {
                    free(ins->columns[i]);
                }
                free(ins->columns);
            }
            if (ins->values) {
                for (size_t i = 0; i < ins->value_count; i++) {
                    value_free(ins->values[i]);
                }
                free(ins->values);
            }
            free(ins);
            break;
        }

        case AST_SELECT: {
            SelectNode* sel = (SelectNode*)node;
            if (sel->table_name) {
                free(sel->table_name);
            }
            if (sel->columns) {
                for (size_t i = 0; i < sel->column_count; i++) {
                    free(sel->columns[i]);
                }
                free(sel->columns);
            }
            // Free JOIN chain
            // Free JOIN chain (ast_free handles the chain recursively)
            if (sel->join_clause) {
                ast_free((ASTNode*)sel->join_clause);
            }
            if (sel->where) {
                ast_free(sel->where);
            }
            free(sel);
            break;
        }

        case AST_DROP_TABLE: {
            DropTableNode* drop = (DropTableNode*)node;
            if (drop->table_name) {
                free(drop->table_name);
            }
            free(drop);
            break;
        }

        case AST_CREATE_INDEX: {
            CreateIndexNode* ci = (CreateIndexNode*)node;
            if (ci->index_name) {
                free(ci->index_name);
            }
            if (ci->table_name) {
                free(ci->table_name);
            }
            if (ci->column_name) {
                free(ci->column_name);
            }
            free(ci);
            break;
        }

        case AST_DROP_INDEX: {
            DropIndexNode* di = (DropIndexNode*)node;
            if (di->index_name) {
                free(di->index_name);
            }
            free(di);
            break;
        }

        case AST_UPDATE: {
            UpdateNode* upd = (UpdateNode*)node;
            if (upd->table_name) {
                free(upd->table_name);
            }
            if (upd->column_name) {
                free(upd->column_name);
            }
            if (upd->new_value) {
                value_free(upd->new_value);
            }
            if (upd->where) {
                ast_free(upd->where);
            }
            free(upd);
            break;
        }

        case AST_DELETE: {
            DeleteNode* del = (DeleteNode*)node;
            if (del->table_name) {
                free(del->table_name);
            }
            if (del->where) {
                ast_free(del->where);
            }
            free(del);
            break;
        }

        case AST_IDENTIFIER: {
            IdentifierNode* id = (IdentifierNode*)node;
            if (id->name) free(id->name);
            free(id);
            break;
        }

        case AST_LITERAL: {
            LiteralNode* lit = (LiteralNode*)node;
            if (lit->value) value_free(lit->value);
            free(lit);
            break;
        }

        case AST_CONDITION: {
            ConditionNode* cond = (ConditionNode*)node;
            if (cond->left_operand) ast_free(cond->left_operand);   // Recursive
            if (cond->right_operand) ast_free(cond->right_operand); // Recursive
            free(cond);
            break;
        }

        case AST_LOGICAL_OP: {
            LogicalOpNode* logical = (LogicalOpNode*)node;
            if (logical->left_condition) ast_free(logical->left_condition);   // Recursive
            if (logical->right_condition) ast_free(logical->right_condition); // Recursive
            free(logical);
            break;
        }

        case AST_QUALIFIED_IDENTIFIER: {
            QualifiedIdentifierNode* qi = (QualifiedIdentifierNode*)node;
            if (qi->table_name) free(qi->table_name);
            if (qi->column_name) free(qi->column_name);
            free(qi);
            break;
        }

        case AST_JOIN_CLAUSE: {
            JoinClauseNode* join = (JoinClauseNode*)node;
            if (join->table_name) free(join->table_name);
            if (join->on_condition) ast_free(join->on_condition);  // Recursive!
            if (join->next) ast_free((ASTNode*)join->next);        // Chain cleanup
            free(join);
            break;
        }

        default:
            // Unknown type, just free
            free(node);
            break;
    }
}

const char* ast_node_type_name(ASTNodeType type) {
    switch (type) {
        case AST_CREATE_TABLE: return "CREATE_TABLE";
        case AST_INSERT: return "INSERT";
        case AST_SELECT: return "SELECT";
        case AST_DROP_TABLE: return "DROP_TABLE";
        case AST_UPDATE: return "UPDATE";
        case AST_DELETE: return "DELETE";
        case AST_IDENTIFIER: return "IDENTIFIER";
        case AST_LITERAL: return "LITERAL";
        case AST_CONDITION: return "CONDITION";
        case AST_LOGICAL_OP: return "LOGICAL_OP";
        case AST_JOIN_CLAUSE: return "JOIN_CLAUSE";
        case AST_QUALIFIED_IDENTIFIER: return "QUALIFIED_IDENTIFIER";
        default: return "UNKNOWN";
    }
}
