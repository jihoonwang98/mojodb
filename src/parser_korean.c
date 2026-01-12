#define _POSIX_C_SOURCE 200809L
#include "../include/parser.h"
#include "../include/tokenizer.h"
#include "../include/ast.h"
#include <stdlib.h>
#include <string.h>

/* ============================================================
 * Forward Declarations (Internal Helpers)
 * ============================================================ */

static ColumnDef* parse_korean_column_definitions(Parser* parser, size_t* count_out);
static Value** parse_korean_value_list(Parser* parser, size_t* count_out);
static char** parse_korean_column_list(Parser* parser, size_t* count_out);
static DataType parse_korean_data_type(Parser* parser);

/* ============================================================
 * CREATE TABLE Parser (Korean)
 * ============================================================ */

static CreateTableNode* parse_korean_create_table(Parser* parser, const char* table_name) {
    // <table_name> 테이블 생성 (<column_definitions>)
    // Note: table_name is already consumed, we're at TOKEN_테이블

    char* table_name_copy = strdup(table_name);

    // Consume 테이블
    if (parser_expect(parser, TOKEN_테이블) != STATUS_SUCCESS) {
        free(table_name_copy);
        return NULL;
    }

    // Consume 생성
    if (parser_expect(parser, TOKEN_생성) != STATUS_SUCCESS) {
        free(table_name_copy);
        return NULL;
    }

    // Expect opening parenthesis
    if (parser_expect(parser, TOKEN_LPAREN) != STATUS_SUCCESS) {
        free(table_name_copy);
        return NULL;
    }

    // Parse column definitions
    size_t column_count = 0;
    ColumnDef* columns = parse_korean_column_definitions(parser, &column_count);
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

    // Create AST node
    CreateTableNode* node = create_table_node_create(table_name_copy, columns, column_count);
    free(table_name_copy);

    return node;
}

static ColumnDef* parse_korean_column_definitions(Parser* parser, size_t* count_out) {
    // <column_name> <type> [기본 키], ...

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
        DataType type = parse_korean_data_type(parser);
        if (type != TYPE_INTEGER && type != TYPE_TEXT) {
            parser_error(parser, "Invalid data type");
            for (size_t i = 0; i <= count; i++) {
                free(columns[i].column_name);
            }
            free(columns);
            return NULL;
        }
        columns[count].type = type;

        // Check for 기본 키 (PRIMARY KEY)
        bool is_pk = false;
        if (parser_match(parser, TOKEN_기본)) {
            parser_advance(parser);
            if (parser_expect(parser, TOKEN_키) == STATUS_SUCCESS) {
                is_pk = true;
            }
        } else if (parser_match(parser, TOKEN_주요)) {
            // Alternative: 주요 키
            parser_advance(parser);
            if (parser_expect(parser, TOKEN_키) == STATUS_SUCCESS) {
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

static DataType parse_korean_data_type(Parser* parser) {
    TokenType type = parser_current_type(parser);

    if (type == TOKEN_정수 || type == TOKEN_TYPE_INTEGER) {
        parser_advance(parser);
        return TYPE_INTEGER;
    } else if (type == TOKEN_문자열 || type == TOKEN_TYPE_TEXT) {
        parser_advance(parser);
        return TYPE_TEXT;
    } else {
        return (DataType)-1; // Invalid
    }
}

/* ============================================================
 * INSERT Parser (Korean)
 * ============================================================ */

static InsertNode* parse_korean_insert(Parser* parser, const char* table_name) {
    // <table_name>에 (<values>) 삽입
    // Note: table_name is already consumed, we're at TOKEN_에

    char* table_name_copy = strdup(table_name);

    // Consume 에
    if (parser_expect(parser, TOKEN_에) != STATUS_SUCCESS) {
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
    Value** values = parse_korean_value_list(parser, &value_count);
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

    // Consume 삽입
    if (parser_expect(parser, TOKEN_삽입) != STATUS_SUCCESS) {
        free(table_name_copy);
        for (size_t i = 0; i < value_count; i++) {
            value_free(values[i]);
        }
        free(values);
        return NULL;
    }

    // Create AST node (no column list, so NULL)
    InsertNode* node = insert_node_create(table_name_copy, NULL, 0, values, value_count);
    free(table_name_copy);

    return node;
}

static Value** parse_korean_value_list(Parser* parser, size_t* count_out) {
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
 * SELECT Parser (Korean)
 * ============================================================ */

static SelectNode* parse_korean_select(Parser* parser, const char* table_name) {
    // <table_name>에서 [<columns>] 조회
    // Note: table_name is already consumed, we're at TOKEN_에서

    char* table_name_copy = strdup(table_name);

    // Consume 에서
    if (parser_expect(parser, TOKEN_에서) != STATUS_SUCCESS) {
        free(table_name_copy);
        return NULL;
    }

    // Parse column list or 모든 컬럼
    char** columns = NULL;
    size_t column_count = 0;

    if (parser_match(parser, TOKEN_모든) || parser_match(parser, TOKEN_전체) ||
        parser_match(parser, TOKEN_모두)) {
        // <table>에서 모든 컬럼 조회
        parser_advance(parser);

        // Consume 컬럼 (optional)
        if (parser_match(parser, TOKEN_컬럼)) {
            parser_advance(parser);
        }

        columns = NULL;
        column_count = 0;
    } else if (parser_match(parser, TOKEN_ASTERISK)) {
        // Alternative: <table>에서 * 조회
        parser_advance(parser);
        columns = NULL;
        column_count = 0;
    } else {
        // <table>에서 id, name 조회
        columns = parse_korean_column_list(parser, &column_count);
        if (!columns) {
            free(table_name_copy);
            return NULL;
        }
    }

    // Consume 조회
    if (parser_expect(parser, TOKEN_조회) != STATUS_SUCCESS) {
        free(table_name_copy);
        if (columns) {
            for (size_t i = 0; i < column_count; i++) {
                free(columns[i]);
            }
            free(columns);
        }
        return NULL;
    }

    // Create AST node (no WHERE clause for now)
    SelectNode* node = select_node_create(columns, column_count, table_name_copy, NULL);
    free(table_name_copy);

    return node;
}

static char** parse_korean_column_list(Parser* parser, size_t* count_out) {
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
 * Main Entry Point
 * ============================================================ */

ASTNode* parse_korean_statement(Parser* parser) {
    // Korean SQL detection requires looking at second token
    // to determine statement type
    // Pattern: <table_name> <keyword> ...

    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Korean SQL must start with table name");
        return NULL;
    }

    // Get table name
    const char* table_name = parser_current_value(parser);
    char* table_name_copy = strdup(table_name);

    // Advance to next token to determine statement type
    if (parser_advance(parser) != STATUS_SUCCESS) {
        free(table_name_copy);
        return NULL;
    }

    TokenType next_type = parser_current_type(parser);
    ASTNode* result = NULL;

    if (next_type == TOKEN_테이블) {
        // <table> 테이블 생성 -> CREATE TABLE
        result = (ASTNode*)parse_korean_create_table(parser, table_name_copy);
    } else if (next_type == TOKEN_에) {
        // <table>에 (...) 삽입 -> INSERT
        result = (ASTNode*)parse_korean_insert(parser, table_name_copy);
    } else if (next_type == TOKEN_에서) {
        // <table>에서 ... 조회 -> SELECT
        result = (ASTNode*)parse_korean_select(parser, table_name_copy);
    } else {
        parser_error(parser, "Unknown Korean statement type");
        free(table_name_copy);
        return NULL;
    }

    free(table_name_copy);
    return result;
}
