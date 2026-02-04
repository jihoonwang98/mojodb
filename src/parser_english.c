#define _POSIX_C_SOURCE 200809L
#include "../include/parser.h"
#include "../include/tokenizer.h"
#include "../include/ast.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================
 * Forward Declarations (Internal Helpers)
 * ============================================================ */

static ColumnDef* parse_column_definitions(Parser* parser, size_t* count_out);
static Value** parse_value_list(Parser* parser, size_t* count_out);
static Value* parse_single_value(Parser* parser);
static char** parse_column_list(Parser* parser, size_t* count_out);
static DataType parse_data_type(Parser* parser);
static ASTNode* parse_english_where_clause(Parser* parser);
static ASTNode* parse_operand(Parser* parser);
static ASTNode* parse_condition(Parser* parser);
static ASTNode* parse_and_expression(Parser* parser);
static ASTNode* parse_or_expression(Parser* parser);
static ASTNode* parse_join_on_condition(Parser* parser);
static JoinClauseNode* parse_english_join_clause(Parser* parser);
static DropTableNode* parse_english_drop_table(Parser* parser);
static CreateIndexNode* parse_english_create_index(Parser* parser);
static DropIndexNode* parse_english_drop_index(Parser* parser);

/* ============================================================
 * CREATE TABLE Parser
 * ============================================================ */

static CreateTableNode* parse_english_create_table(Parser* parser) {
    // CREATE TABLE <table_name> (<column_definitions>) ;

    // Consume CREATE
    if (parser_expect(parser, TOKEN_CREATE) != STATUS_SUCCESS) {
        return NULL;
    }

    // Consume TABLE
    if (parser_expect(parser, TOKEN_TABLE) != STATUS_SUCCESS) {
        return NULL;
    }

    // Get table name
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected table name");
        return NULL;
    }
    const char* table_name = parser_current_value(parser);
    char* table_name_copy = strdup(table_name);
    parser_advance(parser);

    // Expect opening parenthesis
    if (parser_expect(parser, TOKEN_LPAREN) != STATUS_SUCCESS) {
        free(table_name_copy);
        return NULL;
    }

    // Parse column definitions
    size_t column_count = 0;
    ColumnDef* columns = parse_column_definitions(parser, &column_count);
    if (!columns) {
        free(table_name_copy);
        return NULL;
    }

    // Expect closing parenthesis
    if (parser_expect(parser, TOKEN_RPAREN) != STATUS_SUCCESS) {
        free(table_name_copy);
        for (size_t i = 0; i < column_count; i++) {
            free(columns[i].column_name);
        }
        free(columns);
        return NULL;
    }

    // Optional semicolon
    if (parser_match(parser, TOKEN_SEMICOLON)) {
        parser_advance(parser);
    }

    // Create AST node
    CreateTableNode* node = create_table_node_create(table_name_copy, columns, column_count);
    free(table_name_copy);

    return node;
}

static ColumnDef* parse_column_definitions(Parser* parser, size_t* count_out) {
    // <column_name> <type> [PRIMARY KEY], ...

    size_t capacity = 4;
    size_t count = 0;
    ColumnDef* columns = malloc(capacity * sizeof(ColumnDef));
    if (!columns) return NULL;

    while (true) {
        // Expand if needed
        if (count >= capacity) {
            capacity *= 2;
            ColumnDef* new_columns = realloc(columns, capacity * sizeof(ColumnDef));
            if (!new_columns) {
                for (size_t i = 0; i < count; i++) {
                    free(columns[i].column_name);
                }
                free(columns);
                return NULL;
            }
            columns = new_columns;
        }

        // Parse column name
        if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
            parser_error(parser, "Expected column name");
            for (size_t i = 0; i < count; i++) {
                free(columns[i].column_name);
            }
            free(columns);
            return NULL;
        }
        const char* col_name = parser_current_value(parser);
        columns[count].column_name = strdup(col_name);
        parser_advance(parser);

        // Parse data type
        DataType type = parse_data_type(parser);
        if (type != TYPE_INTEGER && type != TYPE_TEXT) {
            parser_error(parser, "Invalid data type");
            for (size_t i = 0; i <= count; i++) {
                free(columns[i].column_name);
            }
            free(columns);
            return NULL;
        }
        columns[count].type = type;

        // Check for PRIMARY KEY
        bool is_pk = false;
        if (parser_match(parser, TOKEN_PRIMARY)) {
            parser_advance(parser);
            if (parser_expect(parser, TOKEN_KEY) == STATUS_SUCCESS) {
                is_pk = true;
            }
        }
        columns[count].is_primary_key = is_pk;

        count++;

        // Check for comma (more columns)
        if (parser_match(parser, TOKEN_COMMA)) {
            parser_advance(parser);
        } else {
            break; // No more columns
        }
    }

    *count_out = count;
    return columns;
}

/* ============================================================
 * DROP TABLE Parsing (P5.2)
 * ============================================================ */

static DropTableNode* parse_english_drop_table(Parser* parser) {
    // DROP TABLE <table_name> ;

    // Consume DROP
    if (parser_expect(parser, TOKEN_DROP) != STATUS_SUCCESS) {
        return NULL;
    }

    // Consume TABLE
    if (parser_expect(parser, TOKEN_TABLE) != STATUS_SUCCESS) {
        return NULL;
    }

    // Get table name
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected table name after TABLE");
        return NULL;
    }
    char* table_name = strdup(parser_current_value(parser));
    parser_advance(parser);

    // Optional semicolon
    if (parser_match(parser, TOKEN_SEMICOLON)) {
        parser_advance(parser);
    }

    // Create AST node
    DropTableNode* node = drop_table_node_create(table_name);
    free(table_name);

    return node;
}

/* ============================================================
 * CREATE INDEX Parsing (P5.2)
 * ============================================================ */

static CreateIndexNode* parse_english_create_index(Parser* parser) {
    // Syntax: CREATE [UNIQUE] INDEX index_name ON table_name(column_name);

    // 1. Expect CREATE
    if (parser_expect(parser, TOKEN_CREATE) != STATUS_SUCCESS) {
        return NULL;
    }

    // 2. Check for optional UNIQUE
    bool is_unique = false;
    if (parser_match(parser, TOKEN_UNIQUE)) {
        is_unique = true;
        parser_advance(parser);
    }

    // 3. Expect INDEX
    if (parser_expect(parser, TOKEN_INDEX) != STATUS_SUCCESS) {
        return NULL;
    }

    // 4. Get index name (IDENTIFIER)
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected index name after INDEX");
        return NULL;
    }
    char* index_name = strdup(parser_current_value(parser));
    parser_advance(parser);

    // 5. Expect ON
    if (parser_expect(parser, TOKEN_ON) != STATUS_SUCCESS) {
        free(index_name);
        return NULL;
    }

    // 6. Get table name (IDENTIFIER)
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected table name after ON");
        free(index_name);
        return NULL;
    }
    char* table_name = strdup(parser_current_value(parser));
    parser_advance(parser);

    // 7. Expect (
    if (parser_expect(parser, TOKEN_LPAREN) != STATUS_SUCCESS) {
        free(index_name);
        free(table_name);
        return NULL;
    }

    // 8. Get column name (IDENTIFIER)
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected column name");
        free(index_name);
        free(table_name);
        return NULL;
    }
    char* column_name = strdup(parser_current_value(parser));
    parser_advance(parser);

    // 9. Expect )
    if (parser_expect(parser, TOKEN_RPAREN) != STATUS_SUCCESS) {
        free(index_name);
        free(table_name);
        free(column_name);
        return NULL;
    }

    // 10. Optional semicolon
    if (parser_match(parser, TOKEN_SEMICOLON)) {
        parser_advance(parser);
    }

    // 11. Create AST node
    CreateIndexNode* node = create_index_node_create(index_name, table_name,
                                                     column_name, is_unique);

    free(index_name);
    free(table_name);
    free(column_name);

    return node;
}

/* ============================================================
 * DROP INDEX Parsing (P5.2)
 * ============================================================ */

static DropIndexNode* parse_english_drop_index(Parser* parser) {
    // Syntax: DROP INDEX index_name;

    // 1. Expect DROP
    if (parser_expect(parser, TOKEN_DROP) != STATUS_SUCCESS) {
        return NULL;
    }

    // 2. Expect INDEX
    if (parser_expect(parser, TOKEN_INDEX) != STATUS_SUCCESS) {
        return NULL;
    }

    // 3. Get index name (IDENTIFIER)
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected index name after INDEX");
        return NULL;
    }
    char* index_name = strdup(parser_current_value(parser));
    parser_advance(parser);

    // 4. Optional semicolon
    if (parser_match(parser, TOKEN_SEMICOLON)) {
        parser_advance(parser);
    }

    // 5. Create AST node
    DropIndexNode* node = drop_index_node_create(index_name);
    free(index_name);

    return node;
}

static DataType parse_data_type(Parser* parser) {
    TokenType type = parser_current_type(parser);

    if (type == TOKEN_TYPE_INTEGER || type == TOKEN_정수) {
        parser_advance(parser);
        return TYPE_INTEGER;
    } else if (type == TOKEN_TYPE_TEXT || type == TOKEN_문자열) {
        parser_advance(parser);
        return TYPE_TEXT;
    } else {
        return (DataType)-1; // Invalid
    }
}

/* ============================================================
 * INSERT Parser
 * ============================================================ */

static InsertNode* parse_english_insert(Parser* parser) {
    // INSERT INTO <table_name> VALUES (<values>) ;

    // Consume INSERT
    if (parser_expect(parser, TOKEN_INSERT) != STATUS_SUCCESS) {
        return NULL;
    }

    // Consume INTO
    if (parser_expect(parser, TOKEN_INTO) != STATUS_SUCCESS) {
        return NULL;
    }

    // Get table name
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected table name");
        return NULL;
    }
    const char* table_name = parser_current_value(parser);
    char* table_name_copy = strdup(table_name);
    parser_advance(parser);

    // Consume VALUES
    if (parser_expect(parser, TOKEN_VALUES) != STATUS_SUCCESS) {
        free(table_name_copy);
        return NULL;
    }

    // Expect opening parenthesis
    if (parser_expect(parser, TOKEN_LPAREN) != STATUS_SUCCESS) {
        free(table_name_copy);
        return NULL;
    }

    // Parse value list
    size_t value_count = 0;
    Value** values = parse_value_list(parser, &value_count);
    if (!values) {
        free(table_name_copy);
        return NULL;
    }

    // Expect closing parenthesis
    if (parser_expect(parser, TOKEN_RPAREN) != STATUS_SUCCESS) {
        free(table_name_copy);
        for (size_t i = 0; i < value_count; i++) {
            value_free(values[i]);
        }
        free(values);
        return NULL;
    }

    // Optional semicolon
    if (parser_match(parser, TOKEN_SEMICOLON)) {
        parser_advance(parser);
    }

    // Create AST node (no column list, so NULL)
    InsertNode* node = insert_node_create(table_name_copy, NULL, 0, values, value_count);
    free(table_name_copy);

    return node;
}

static Value** parse_value_list(Parser* parser, size_t* count_out) {
    // <value>, ...

    size_t capacity = 4;
    size_t count = 0;
    Value** values = malloc(capacity * sizeof(Value*));
    if (!values) return NULL;

    while (true) {
        // Expand if needed
        if (count >= capacity) {
            capacity *= 2;
            Value** new_values = realloc(values, capacity * sizeof(Value*));
            if (!new_values) {
                for (size_t i = 0; i < count; i++) {
                    value_free(values[i]);
                }
                free(values);
                return NULL;
            }
            values = new_values;
        }

        // Parse value
        TokenType type = parser_current_type(parser);
        if (type == TOKEN_INTEGER_LITERAL) {
            const char* int_str = parser_current_value(parser);
            i64 int_val = atoll(int_str);
            values[count] = value_create_integer(int_val);
            parser_advance(parser);
        } else if (type == TOKEN_STRING_LITERAL) {
            const char* str_val = parser_current_value(parser);
            values[count] = value_create_text(str_val);
            parser_advance(parser);
        } else {
            parser_error(parser, "Expected integer or string literal");
            for (size_t i = 0; i < count; i++) {
                value_free(values[i]);
            }
            free(values);
            return NULL;
        }

        count++;

        // Check for comma (more values)
        if (parser_match(parser, TOKEN_COMMA)) {
            parser_advance(parser);
        } else {
            break; // No more values
        }
    }

    *count_out = count;
    return values;
}

/* ============================================================
 * SELECT Parser
 * ============================================================ */

static SelectNode* parse_english_select(Parser* parser) {
    // SELECT <columns> FROM <table_name> ;

    // Consume SELECT
    if (parser_expect(parser, TOKEN_SELECT) != STATUS_SUCCESS) {
        return NULL;
    }

    // Parse column list or *
    char** columns = NULL;
    size_t column_count = 0;

    if (parser_match(parser, TOKEN_ASTERISK)) {
        // SELECT *
        parser_advance(parser);
        columns = NULL;
        column_count = 0;
    } else {
        // SELECT id, name, ...
        columns = parse_column_list(parser, &column_count);
        if (!columns) {
            return NULL;
        }
    }

    // Consume FROM
    if (parser_expect(parser, TOKEN_FROM) != STATUS_SUCCESS) {
        if (columns) {
            for (size_t i = 0; i < column_count; i++) {
                free(columns[i]);
            }
            free(columns);
        }
        return NULL;
    }

    // Get table name
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected table name");
        if (columns) {
            for (size_t i = 0; i < column_count; i++) {
                free(columns[i]);
            }
            free(columns);
        }
        return NULL;
    }
    const char* table_name = parser_current_value(parser);
    char* table_name_copy = strdup(table_name);
    if (!table_name_copy) {
        if (columns) {
            for (size_t i = 0; i < column_count; i++) {
                free(columns[i]);
            }
            free(columns);
        }
        return NULL;
    }
    parser_advance(parser);

    // Parse optional JOIN clause(s)
    JoinClauseNode* join = parse_english_join_clause(parser);

    // Check for JOIN parsing errors
    if (parser_has_errors(parser)) {
        free(table_name_copy);
        if (columns) {
            for (size_t i = 0; i < column_count; i++) {
                free(columns[i]);
            }
            free(columns);
        }
        if (join) {
            ast_free((ASTNode*)join);
        }
        return NULL;
    }

    // Parse optional WHERE clause
    ASTNode* where = parse_english_where_clause(parser);

    // Check for parsing errors in WHERE clause
    if (parser_has_errors(parser)) {
        if (columns) {
            for (size_t i = 0; i < column_count; i++) {
                free(columns[i]);
            }
            free(columns);
        }
        free(table_name_copy);
        if (join) {
            ast_free((ASTNode*)join);
        }
        if (where) {
            ast_free(where);
        }
        return NULL;
    }

    // Optional semicolon
    if (parser_match(parser, TOKEN_SEMICOLON)) {
        parser_advance(parser);
    }

    // Create AST node with JOIN and WHERE clauses
    SelectNode* node = select_node_create(columns, column_count, table_name_copy, join, where);
    free(table_name_copy);

    return node;
}

static char** parse_column_list(Parser* parser, size_t* count_out) {
    // <column_name>, ... or <table.column>, ...

    size_t capacity = 4;
    size_t count = 0;
    char** columns = malloc(capacity * sizeof(char*));
    if (!columns) return NULL;

    while (true) {
        // Expand if needed
        if (count >= capacity) {
            capacity *= 2;
            char** new_columns = realloc(columns, capacity * sizeof(char*));
            if (!new_columns) {
                for (size_t i = 0; i < count; i++) {
                    free(columns[i]);
                }
                free(columns);
                return NULL;
            }
            columns = new_columns;
        }

        // Parse column name (simple or qualified)
        if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
            parser_error(parser, "Expected column name");
            for (size_t i = 0; i < count; i++) {
                free(columns[i]);
            }
            free(columns);
            return NULL;
        }

        // Save first name before advancing (pointer becomes invalid after advance)
        char* first_name = strdup(parser_current_value(parser));
        if (!first_name) {
            for (size_t i = 0; i < count; i++) {
                free(columns[i]);
            }
            free(columns);
            return NULL;
        }
        parser_advance(parser);

        // Check for DOT (table.column pattern)
        if (parser_match(parser, TOKEN_DOT)) {
            parser_advance(parser);  // Consume DOT

            // Expect column name
            if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
                parser_error(parser, "Expected column name after '.'");
                free(first_name);
                for (size_t i = 0; i < count; i++) {
                    free(columns[i]);
                }
                free(columns);
                return NULL;
            }

            // Save column name before advancing (pointer becomes invalid after advance)
            char* column_name = strdup(parser_current_value(parser));
            if (!column_name) {
                free(first_name);
                for (size_t i = 0; i < count; i++) {
                    free(columns[i]);
                }
                free(columns);
                return NULL;
            }
            parser_advance(parser);

            // Create "table.column" string
            size_t len = strlen(first_name) + 1 + strlen(column_name) + 1;  // +1 for dot, +1 for null
            char* qualified = malloc(len);
            if (!qualified) {
                free(first_name);
                free(column_name);
                for (size_t i = 0; i < count; i++) {
                    free(columns[i]);
                }
                free(columns);
                return NULL;
            }
            snprintf(qualified, len, "%s.%s", first_name, column_name);
            free(first_name);    // No longer needed
            free(column_name);   // No longer needed
            columns[count] = qualified;
        } else {
            // Simple column name (already have a copy in first_name)
            columns[count] = first_name;
        }

        count++;

        // Check for comma (more columns)
        if (parser_match(parser, TOKEN_COMMA)) {
            parser_advance(parser);
        } else {
            break; // No more columns
        }
    }

    *count_out = count;
    return columns;
}

/* ============================================================
 * Value Parsing Helper
 * ============================================================ */

static Value* parse_single_value(Parser* parser) {
    TokenType type = parser_current_type(parser);

    if (type == TOKEN_INTEGER_LITERAL) {
        const char* int_str = parser_current_value(parser);
        i64 int_val = atoll(int_str);
        Value* value = value_create_integer(int_val);
        parser_advance(parser);
        return value;
    } else if (type == TOKEN_STRING_LITERAL) {
        const char* str_val = parser_current_value(parser);
        Value* value = value_create_text(str_val);
        parser_advance(parser);
        return value;
    } else {
        parser_error(parser, "Expected integer or string literal");
        return NULL;
    }
}

/* ============================================================
 * WHERE Clause Parser
 * ============================================================ */

/**
 * Parse an operand (column name or literal value).
 *
 * Supports qualified identifiers: table.column
 * Returns: ASTNode* (IDENTIFIER, QUALIFIED_IDENTIFIER, or LITERAL)
 */
static ASTNode* parse_operand(Parser* parser) {
    TokenType type = parser_current_type(parser);

    // Case 1: Column identifier (simple or qualified)
    if (type == TOKEN_IDENTIFIER) {
        // Save first name before advancing (pointer becomes invalid after advance)
        char* first_name = strdup(parser_current_value(parser));
        if (!first_name) {
            parser_error(parser, "Memory allocation failed");
            return NULL;
        }
        parser_advance(parser);

        // Check for DOT (table.column pattern)
        if (parser_match(parser, TOKEN_DOT)) {
            parser_advance(parser);  // Consume DOT

            // Expect column name
            if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
                parser_error(parser, "Expected column name after '.'");
                free(first_name);
                return NULL;
            }

            // Save column name before advancing (pointer becomes invalid after advance)
            char* column_name = strdup(parser_current_value(parser));
            if (!column_name) {
                parser_error(parser, "Memory allocation failed");
                free(first_name);
                return NULL;
            }
            parser_advance(parser);

            // Create qualified identifier: table.column
            ASTNode* node = (ASTNode*)qualified_identifier_node_create(
                first_name,    // table name
                column_name    // column name
            );
            free(first_name);    // qualified_identifier_node_create copies it
            free(column_name);   // qualified_identifier_node_create copies it
            return node;
        } else {
            // Simple identifier (unqualified column)
            ASTNode* node = (ASTNode*)identifier_node_create(first_name);
            free(first_name);  // identifier_node_create copies it
            return node;
        }
    }

    // Case 2: Integer literal
    if (type == TOKEN_INTEGER_LITERAL) {
        const char* value_str = parser_current_value(parser);
        i64 value = atoll(value_str);
        Value* val = value_create_integer(value);
        ASTNode* node = (ASTNode*)literal_node_create(val);
        parser_advance(parser);
        return node;
    }

    // Case 3: String literal
    if (type == TOKEN_STRING_LITERAL) {
        const char* value_str = parser_current_value(parser);
        Value* val = value_create_text(value_str);
        ASTNode* node = (ASTNode*)literal_node_create(val);
        parser_advance(parser);
        return node;
    }

    // Error: Invalid operand
    parser_error(parser, "Expected column name or literal value in WHERE clause");
    return NULL;
}

/**
 * Parse a comparison condition: operand operator operand
 * Returns: ASTNode* (CONDITION node)
 */
static ASTNode* parse_condition(Parser* parser) {
    // Parse left operand
    ASTNode* left = parse_operand(parser);
    if (!left) return NULL;

    // Get comparison operator
    TokenType op = parser_current_type(parser);
    if (op != TOKEN_EQUALS && op != TOKEN_NE &&
        op != TOKEN_LT && op != TOKEN_GT &&
        op != TOKEN_LE && op != TOKEN_GE) {
        parser_error(parser, "Expected comparison operator (=, !=, <, >, <=, >=)");
        ast_free(left);
        return NULL;
    }
    parser_advance(parser);

    // Parse right operand
    ASTNode* right = parse_operand(parser);
    if (!right) {
        ast_free(left);
        return NULL;
    }

    // Create condition node
    return (ASTNode*)condition_node_create(left, op, right);
}

/**
 * Parse AND expression: condition AND condition AND ...
 * Returns: ASTNode* (CONDITION or LOGICAL_OP with AND)
 */
static ASTNode* parse_and_expression(Parser* parser) {
    // Parse first condition
    ASTNode* left = parse_condition(parser);
    if (!left) return NULL;

    // Check for AND operators
    while (parser_match(parser, TOKEN_AND)) {
        parser_advance(parser);

        // Parse next condition
        ASTNode* right = parse_condition(parser);
        if (!right) {
            ast_free(left);
            return NULL;
        }

        // Combine with AND
        left = (ASTNode*)logical_op_node_create(left, TOKEN_AND, right);
        if (!left) {
            // logical_op_node_create failed (memory allocation)
            return NULL;
        }
    }

    return left;
}

/**
 * Parse OR expression: and_expression OR and_expression OR ...
 * Returns: ASTNode* (CONDITION or LOGICAL_OP with OR/AND)
 */
static ASTNode* parse_or_expression(Parser* parser) {
    // Parse first AND expression
    ASTNode* left = parse_and_expression(parser);
    if (!left) return NULL;

    // Check for OR operators
    while (parser_match(parser, TOKEN_OR)) {
        parser_advance(parser);

        // Parse next AND expression
        ASTNode* right = parse_and_expression(parser);
        if (!right) {
            ast_free(left);
            return NULL;
        }

        // Combine with OR
        left = (ASTNode*)logical_op_node_create(left, TOKEN_OR, right);
        if (!left) {
            return NULL;
        }
    }

    return left;
}

/**
 * Parse WHERE clause: WHERE <expression>
 * Returns: ASTNode* (WHERE expression tree, or NULL if no WHERE)
 */
static ASTNode* parse_english_where_clause(Parser* parser) {
    // WHERE keyword is optional (for backward compatibility)
    if (!parser_match(parser, TOKEN_WHERE)) {
        return NULL;  // No WHERE clause
    }

    parser_advance(parser);  // Consume WHERE

    // Parse the WHERE expression
    ASTNode* where_expr = parse_or_expression(parser);
    if (!where_expr) {
        // Error already recorded by parse_or_expression
        return NULL;
    }

    return where_expr;
}

/* ============================================================
 * JOIN Clause Parser (P4.3)
 * ============================================================ */

/**
 * Parse JOIN ON condition.
 *
 * Grammar:
 *   ON <or_expression>
 *
 * Example: ON users.id = orders.user_id
 * Example: ON users.id = orders.user_id AND orders.amount > 100
 *
 * @param parser Parser state
 * @return ASTNode* representing the ON condition, or NULL on error
 */
static ASTNode* parse_join_on_condition(Parser* parser) {
    // Expect ON keyword
    if (parser_expect(parser, TOKEN_ON) != STATUS_SUCCESS) {
        parser_error(parser, "Expected ON keyword in JOIN clause");
        return NULL;
    }

    // Parse condition expression (reuse existing expression parser)
    // This supports: OR > AND > comparisons
    ASTNode* condition = parse_or_expression(parser);

    if (!condition) {
        parser_error(parser, "Invalid condition after ON keyword");
        return NULL;
    }

    return condition;
}

/**
 * Parse optional JOIN clause(s).
 *
 * Grammar:
 *   [INNER] JOIN <table_name> ON <condition> [JOIN ...]
 *
 * Examples:
 *   INNER JOIN orders ON users.id = orders.user_id
 *   JOIN orders ON users.id = orders.user_id
 *   JOIN orders ON users.id = orders.user_id JOIN products ON orders.product_id = products.id
 *
 * @param parser Parser state
 * @return JoinClauseNode* representing JOIN chain, or NULL if no JOIN
 */
static JoinClauseNode* parse_english_join_clause(Parser* parser) {
    JoinClauseNode* join_chain = NULL;
    JoinClauseNode* last_join = NULL;

    // Loop to handle multiple JOINs
    while (true) {
        // Check for optional INNER keyword
        if (parser_match(parser, TOKEN_INNER)) {
            parser_advance(parser);
        }

        // Check for JOIN keyword
        if (!parser_match(parser, TOKEN_JOIN)) {
            // No (more) JOIN clauses
            break;
        }
        parser_advance(parser);  // Consume JOIN

        // Parse joined table name
        if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
            parser_error(parser, "Expected table name after JOIN keyword");
            // Cleanup chain
            if (join_chain) {
                ast_free((ASTNode*)join_chain);
            }
            return NULL;
        }

        char* table_name = strdup(parser_current_value(parser));
        if (!table_name) {
            parser_error(parser, "Memory allocation failed");
            if (join_chain) ast_free((ASTNode*)join_chain);
            return NULL;
        }
        parser_advance(parser);

        // Parse ON condition
        ASTNode* on_condition = parse_join_on_condition(parser);
        if (!on_condition) {
            free(table_name);
            if (join_chain) ast_free((ASTNode*)join_chain);
            return NULL;
        }

        // Create JOIN clause node
        JoinClauseNode* join_node = join_clause_node_create(
            table_name,
            on_condition
        );
        free(table_name);  // join_clause_node_create copies it

        if (!join_node) {
            parser_error(parser, "Failed to create JOIN clause node");
            // Note: join_clause_node_create takes ownership of on_condition
            // So we don't free it here (it was already freed or never allocated)
            if (join_chain) ast_free((ASTNode*)join_chain);
            return NULL;
        }

        // Add to chain
        if (!join_chain) {
            // First JOIN
            join_chain = join_node;
            last_join = join_node;
        } else {
            // Subsequent JOIN - append to chain
            last_join->next = join_node;
            last_join = join_node;
        }
    }

    return join_chain;  // May be NULL if no JOIN found
}

/* ============================================================
 * UPDATE Parser
 * ============================================================ */

static UpdateNode* parse_english_update(Parser* parser) {
    // UPDATE table_name SET column_name = value [WHERE condition] ;

    // Consume UPDATE
    if (parser_expect(parser, TOKEN_UPDATE) != STATUS_SUCCESS) {
        return NULL;
    }

    // Get table name
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected table name");
        return NULL;
    }
    char* table_name = strdup(parser_current_value(parser));
    if (!table_name) {
        return NULL;
    }
    parser_advance(parser);

    // Consume SET
    if (parser_expect(parser, TOKEN_SET) != STATUS_SUCCESS) {
        free(table_name);
        return NULL;
    }

    // Get column name
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected column name");
        free(table_name);
        return NULL;
    }
    char* column_name = strdup(parser_current_value(parser));
    if (!column_name) {
        free(table_name);
        return NULL;
    }
    parser_advance(parser);

    // Consume equals sign
    if (parser_expect(parser, TOKEN_EQUALS) != STATUS_SUCCESS) {
        free(table_name);
        free(column_name);
        return NULL;
    }

    // Get new value
    Value* new_value = parse_single_value(parser);
    if (!new_value) {
        free(table_name);
        free(column_name);
        return NULL;
    }

    // Optional WHERE clause
    ASTNode* where = parse_english_where_clause(parser);

    // Optional semicolon
    if (parser_match(parser, TOKEN_SEMICOLON)) {
        parser_advance(parser);
    }

    UpdateNode* node = update_node_create(table_name, column_name, new_value, where);
    free(table_name);
    free(column_name);
    return node;
}

/* ============================================================
 * DELETE Parser
 * ============================================================ */

static DeleteNode* parse_english_delete(Parser* parser) {
    // DELETE FROM table_name [WHERE condition] ;

    // Consume DELETE
    if (parser_expect(parser, TOKEN_DELETE) != STATUS_SUCCESS) {
        return NULL;
    }

    // Consume FROM
    if (parser_expect(parser, TOKEN_FROM) != STATUS_SUCCESS) {
        return NULL;
    }

    // Get table name
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected table name");
        return NULL;
    }
    char* table_name = strdup(parser_current_value(parser));
    if (!table_name) {
        return NULL;
    }
    parser_advance(parser);

    // Optional WHERE clause
    ASTNode* where = parse_english_where_clause(parser);

    // Optional semicolon
    if (parser_match(parser, TOKEN_SEMICOLON)) {
        parser_advance(parser);
    }

    DeleteNode* node = delete_node_create(table_name, where);
    free(table_name);
    return node;
}

/* ============================================================
 * Main Entry Point
 * ============================================================ */

ASTNode* parse_english_statement(Parser* parser) {
    TokenType type = parser_current_type(parser);

    switch (type) {
        case TOKEN_CREATE: {
            // Peek ahead to distinguish CREATE TABLE vs CREATE INDEX
            Token* next = parser_peek_ahead(parser, 1);

            // Check for optional UNIQUE before INDEX
            Token* next_next = parser_peek_ahead(parser, 2);

            ASTNode* result = NULL;
            if (next && next->type == TOKEN_TABLE) {
                result = (ASTNode*)parse_english_create_table(parser);
            } else if (next && next->type == TOKEN_INDEX) {
                result = (ASTNode*)parse_english_create_index(parser);
            } else if (next && next->type == TOKEN_UNIQUE &&
                       next_next && next_next->type == TOKEN_INDEX) {
                result = (ASTNode*)parse_english_create_index(parser);
            } else {
                parser_error(parser, "Expected TABLE or INDEX after CREATE");
            }

            // P5.5: Free peeked tokens to prevent memory leak
            if (next) token_free(next);
            if (next_next) token_free(next_next);
            return result;
        }
        case TOKEN_DROP: {
            // Peek ahead to distinguish DROP TABLE vs DROP INDEX
            Token* next = parser_peek_ahead(parser, 1);

            ASTNode* result = NULL;
            if (next && next->type == TOKEN_TABLE) {
                result = (ASTNode*)parse_english_drop_table(parser);
            } else if (next && next->type == TOKEN_INDEX) {
                result = (ASTNode*)parse_english_drop_index(parser);
            } else {
                parser_error(parser, "Expected TABLE or INDEX after DROP");
            }

            // P5.5: Free peeked token to prevent memory leak
            if (next) token_free(next);
            return result;
        }
        case TOKEN_INSERT:
            return (ASTNode*)parse_english_insert(parser);
        case TOKEN_SELECT:
            return (ASTNode*)parse_english_select(parser);
        case TOKEN_UPDATE:
            return (ASTNode*)parse_english_update(parser);
        case TOKEN_DELETE:
            return (ASTNode*)parse_english_delete(parser);
        default:
            parser_error(parser, "Unknown English statement type");
            return NULL;
    }
}
