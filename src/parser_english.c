#define _POSIX_C_SOURCE 200809L
#include "../include/parser.h"
#include "../include/tokenizer.h"
#include "../include/ast.h"
#include <stdlib.h>
#include <string.h>

/* ============================================================
 * Forward Declarations (Internal Helpers)
 * ============================================================ */

static ColumnDef* parse_column_definitions(Parser* parser, size_t* count_out);
static Value** parse_value_list(Parser* parser, size_t* count_out);
static Value* parse_single_value(Parser* parser);
static char** parse_column_list(Parser* parser, size_t* count_out);
static DataType parse_data_type(Parser* parser);
static WhereClause* parse_english_where_clause(Parser* parser);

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
    parser_advance(parser);

    // Optional semicolon
    if (parser_match(parser, TOKEN_SEMICOLON)) {
        parser_advance(parser);
    }

    // Create AST node (no WHERE clause for now)
    SelectNode* node = select_node_create(columns, column_count, table_name_copy, NULL);
    free(table_name_copy);

    return node;
}

static char** parse_column_list(Parser* parser, size_t* count_out) {
    // <column_name>, ...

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

        // Parse column name
        if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
            parser_error(parser, "Expected column name");
            for (size_t i = 0; i < count; i++) {
                free(columns[i]);
            }
            free(columns);
            return NULL;
        }
        const char* col_name = parser_current_value(parser);
        columns[count] = strdup(col_name);
        parser_advance(parser);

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

static WhereClause* parse_english_where_clause(Parser* parser) {
    // WHERE column_name operator value

    if (!parser_match(parser, TOKEN_WHERE)) {
        return NULL;  // No WHERE clause
    }

    parser_advance(parser);

    // Get column name
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected column name in WHERE clause");
        return NULL;
    }
    char* column_name = strdup(parser_current_value(parser));
    if (!column_name) {
        return NULL;
    }
    parser_advance(parser);

    // Get operator
    TokenType op = parser_current_type(parser);
    if (op != TOKEN_EQUALS && op != TOKEN_GT && op != TOKEN_LT &&
        op != TOKEN_NE && op != TOKEN_GE && op != TOKEN_LE) {
        parser_error(parser, "Expected comparison operator (=, >, <, !=, >=, <=)");
        free(column_name);
        return NULL;
    }
    parser_advance(parser);

    // Get value
    Value* value = parse_single_value(parser);
    if (!value) {
        free(column_name);
        return NULL;
    }

    WhereClause* where = where_clause_create(column_name, op, value);
    free(column_name);
    return where;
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
    WhereClause* where = parse_english_where_clause(parser);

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
    WhereClause* where = parse_english_where_clause(parser);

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
        case TOKEN_CREATE:
            return (ASTNode*)parse_english_create_table(parser);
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
