#define _POSIX_C_SOURCE 200809L
#include "../include/parser.h"
#include "../include/tokenizer.h"
#include "../include/ast.h"
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdio.h>

/* ============================================================
 * Forward Declarations (Internal Helpers)
 * ============================================================ */

static ColumnDef* parse_korean_column_definitions(Parser* parser, size_t* count_out);
static Value** parse_korean_value_list(Parser* parser, size_t* count_out);
static Value* parse_single_value(Parser* parser);
static char** parse_korean_column_list(Parser* parser, size_t* count_out);
static DataType parse_korean_data_type(Parser* parser);
static ASTNode* parse_korean_operand(Parser* parser);
static ASTNode* parse_korean_condition(Parser* parser);
static ASTNode* parse_korean_and_expression(Parser* parser);
static ASTNode* parse_korean_or_expression(Parser* parser);
static ASTNode* parse_korean_where_expression(Parser* parser);
static JoinClauseNode* parse_korean_join_clause(Parser* parser, const char* primary_table);
static ASTNode* parse_korean_join_on_condition(Parser* parser);
static CreateIndexNode* parse_korean_create_index(Parser* parser);
static DropIndexNode* parse_korean_drop_index(Parser* parser);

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
 * CREATE INDEX Parser (Korean) - P5.2
 * ============================================================ */

static CreateIndexNode* parse_korean_create_index(Parser* parser) {
    // Syntax: 생성 [유일] 인덱스 index_name ON table_name(column_name);
    // (Korean keywords with English-style structure for simplicity)

    // 1. Expect 생성
    if (parser_expect(parser, TOKEN_생성) != STATUS_SUCCESS) {
        return NULL;
    }

    // 2. Check for optional 유일 (UNIQUE)
    bool is_unique = false;
    if (parser_match(parser, TOKEN_유일)) {
        is_unique = true;
        parser_advance(parser);
    }

    // 3. Expect 인덱스
    if (parser_expect(parser, TOKEN_인덱스) != STATUS_SUCCESS) {
        return NULL;
    }

    // 4. Get index name (IDENTIFIER)
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected index name after 인덱스");
        return NULL;
    }
    char* index_name = strdup(parser_current_value(parser));
    parser_advance(parser);

    // 5. Expect ON (using English ON for simplicity)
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
 * DROP INDEX Parser (Korean) - P5.2
 * ============================================================ */

static DropIndexNode* parse_korean_drop_index(Parser* parser) {
    // Syntax: 삭제 인덱스 index_name;

    // 1. Expect 삭제
    if (parser_expect(parser, TOKEN_삭제) != STATUS_SUCCESS) {
        return NULL;
    }

    // 2. Expect 인덱스
    if (parser_expect(parser, TOKEN_인덱스) != STATUS_SUCCESS) {
        return NULL;
    }

    // 3. Get index name (IDENTIFIER)
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected index name after 인덱스");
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

/**
 * Check if there's a "와/과" (conjunction) ahead in the token stream.
 *
 * Used to detect JOIN pattern:
 *   <table1>와 <table2>를 ... 로 결합하여
 *
 * vs column pattern:
 *   name, age 조회
 *
 * @param parser Parser state
 * @return true if 와/과 found within reasonable lookahead
 */
static bool has_와_ahead(Parser* parser) {
    int lookahead_limit = 10;

    for (int i = 0; i < lookahead_limit; i++) {
        Token* token = parser_peek_ahead(parser, i);
        if (!token) {
            return false;
        }

        TokenType type = token->type;
        token_free(token);

        // Found conjunction particle → JOIN pattern
        if (type == TOKEN_와 || type == TOKEN_과) {
            return true;
        }

        // Hit clause terminator → not JOIN
        if (type == TOKEN_조회 ||
            type == TOKEN_인 ||
            type == TOKEN_EOF ||
            type == TOKEN_SEMICOLON) {
            return false;
        }
    }

    return false;
}

static SelectNode* parse_korean_select(Parser* parser, const char* table_name) {
    // <table_name>에서 [JOIN] [WHERE] [<columns>] 조회
    // Note: table_name is already consumed, we're at TOKEN_에서

    char* table_name_copy = strdup(table_name);
    if (!table_name_copy) {
        return NULL;
    }

    // Consume 에서
    if (parser_expect(parser, TOKEN_에서) != STATUS_SUCCESS) {
        free(table_name_copy);
        return NULL;
    }

    // ===== NEW: Try to parse JOIN clause(s) =====
    JoinClauseNode* join = NULL;

    // Lookahead to detect JOIN pattern (table와 table를 ...)
    if (has_와_ahead(parser)) {
        join = parse_korean_join_clause(parser, table_name);

        if (parser_has_errors(parser)) {
            free(table_name_copy);
            if (join) ast_free((ASTNode*)join);
            return NULL;
        }
    }
    // ===== END NEW =====

    // Parse optional WHERE clause
    // In Korean: WHERE comes BEFORE column list
    ASTNode* where = parse_korean_where_expression(parser);

    if (parser_has_errors(parser)) {
        free(table_name_copy);
        if (join) ast_free((ASTNode*)join);
        if (where) ast_free(where);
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
            if (join) ast_free((ASTNode*)join);
            if (where) ast_free(where);
            return NULL;
        }
    }

    // Consume 조회
    if (parser_expect(parser, TOKEN_조회) != STATUS_SUCCESS) {
        free(table_name_copy);
        if (join) ast_free((ASTNode*)join);
        if (where) ast_free(where);
        if (columns) {
            for (size_t i = 0; i < column_count; i++) {
                free(columns[i]);
            }
            free(columns);
        }
        return NULL;
    }

    // Optional semicolon
    if (parser_match(parser, TOKEN_SEMICOLON)) {
        parser_advance(parser);
    }

    // Create AST node with JOIN clause
    SelectNode* node = select_node_create(
        columns,
        column_count,
        table_name_copy,
        join,    // NEW: pass JOIN chain
        where
    );
    free(table_name_copy);

    return node;
}

static char** parse_korean_column_list(Parser* parser, size_t* count_out) {
    // <column_name>, ... (supports qualified: table.column)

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

        // Parse column name (possibly qualified: table.column)
        if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
            parser_error(parser, "Expected column name");
            for (size_t i = 0; i < count; i++) {
                free(columns[i]);
            }
            free(columns);
            return NULL;
        }

        // IMPORTANT: Copy the identifier BEFORE advancing
        char column_buf[256];
        char first_part_copy[128];
        strncpy(first_part_copy, parser_current_value(parser), sizeof(first_part_copy) - 1);
        first_part_copy[sizeof(first_part_copy) - 1] = '\0';
        parser_advance(parser);

        // Check for DOT (qualified identifier: table.column)
        if (parser_match(parser, TOKEN_DOT)) {
            parser_advance(parser);  // Consume DOT

            if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
                parser_error(parser, "Expected column name after '.'");
                for (size_t i = 0; i < count; i++) {
                    free(columns[i]);
                }
                free(columns);
                return NULL;
            }

            // Copy second part BEFORE advancing
            char second_part_copy[128];
            strncpy(second_part_copy, parser_current_value(parser), sizeof(second_part_copy) - 1);
            second_part_copy[sizeof(second_part_copy) - 1] = '\0';
            parser_advance(parser);

            snprintf(column_buf, sizeof(column_buf), "%s.%s", first_part_copy, second_part_copy);
        } else {
            // Unqualified column
            strncpy(column_buf, first_part_copy, sizeof(column_buf) - 1);
            column_buf[sizeof(column_buf) - 1] = '\0';
        }

        columns[count] = strdup(column_buf);
        if (!columns[count]) {
            for (size_t i = 0; i < count; i++) {
                free(columns[i]);
            }
            free(columns);
            return NULL;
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
 * WHERE Clause Parser (Korean)
 * ============================================================ */

/**
 * Parse operand (column identifier or literal value)
 * Returns: ASTNode* (IDENTIFIER, QUALIFIED_IDENTIFIER, or LITERAL)
 */
static ASTNode* parse_korean_operand(Parser* parser) {
    TokenType type = parser_current_type(parser);

    // Case 1: Column identifier (possibly qualified: table.column)
    if (type == TOKEN_IDENTIFIER) {
        char* first_name = strdup(parser_current_value(parser));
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

            char* column_name = strdup(parser_current_value(parser));
            parser_advance(parser);

            // Create qualified identifier: table.column
            ASTNode* node = (ASTNode*)qualified_identifier_node_create(
                first_name,    // table name
                column_name    // column name
            );
            free(first_name);
            free(column_name);
            return node;
        } else {
            // Simple identifier (unqualified column)
            ASTNode* node = (ASTNode*)identifier_node_create(first_name);
            free(first_name);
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
    parser_error(parser, "Expected column name or literal value");
    return NULL;
}

/**
 * Parse comparison condition: operand operator operand
 * Returns: ASTNode* (CONDITION node)
 */
static ASTNode* parse_korean_condition(Parser* parser) {
    // Parse left operand
    ASTNode* left = parse_korean_operand(parser);
    if (!left) return NULL;

    // Get comparison operator (all 6 supported + TOKEN_가)
    TokenType op = parser_current_type(parser);
    if (op != TOKEN_EQUALS && op != TOKEN_NE &&
        op != TOKEN_LT && op != TOKEN_GT &&
        op != TOKEN_LE && op != TOKEN_GE &&
        op != TOKEN_가) {
        parser_error(parser, "Expected comparison operator (=, !=, <, >, <=, >=) or 가");
        ast_free(left);
        return NULL;
    }
    parser_advance(parser);

    // Map Korean subject particle 가 to EQUALS operator
    TokenType operator = (op == TOKEN_가) ? TOKEN_EQUALS : op;

    // Parse right operand
    ASTNode* right = parse_korean_operand(parser);
    if (!right) {
        ast_free(left);
        return NULL;
    }

    // Create condition node (using mapped operator)
    return (ASTNode*)condition_node_create(left, operator, right);
}

/**
 * Parse AND expression: condition 그리고 condition 그리고 ...
 * Also supports English AND for flexibility
 * Returns: ASTNode* (CONDITION or LOGICAL_OP with 그리고/AND)
 */
static ASTNode* parse_korean_and_expression(Parser* parser) {
    // Parse first condition
    ASTNode* left = parse_korean_condition(parser);
    if (!left) return NULL;

    // Check for 그리고 or AND operators
    while (parser_match(parser, TOKEN_그리고) || parser_match(parser, TOKEN_AND)) {
        TokenType op = parser_current_type(parser);
        parser_advance(parser);

        // Parse next condition
        ASTNode* right = parse_korean_condition(parser);
        if (!right) {
            ast_free(left);
            return NULL;
        }

        // Combine with operator (use whichever was found)
        left = (ASTNode*)logical_op_node_create(left, op, right);
        if (!left) {
            return NULL;
        }
    }

    return left;
}

/**
 * Parse OR expression: and_expression 또는 and_expression 또는 ...
 * Also supports English OR for flexibility
 * Returns: ASTNode* (complex expression tree)
 */
static ASTNode* parse_korean_or_expression(Parser* parser) {
    // Parse first AND expression
    ASTNode* left = parse_korean_and_expression(parser);
    if (!left) return NULL;

    // Check for 또는 or OR operators
    while (parser_match(parser, TOKEN_또는) || parser_match(parser, TOKEN_OR)) {
        TokenType op = parser_current_type(parser);
        parser_advance(parser);

        // Parse next AND expression
        ASTNode* right = parse_korean_and_expression(parser);
        if (!right) {
            ast_free(left);
            return NULL;
        }

        // Combine with operator (use whichever was found)
        left = (ASTNode*)logical_op_node_create(left, op, right);
        if (!left) {
            return NULL;
        }
    }

    return left;
}

/**
 * Check if there's a 인 token somewhere ahead (lookahead for WHERE clause)
 * Returns: true if 인 exists before end of statement, false otherwise
 */
static bool has_인_ahead(Parser* parser) {
    // Use parser_peek_ahead to scan for 인 without modifying parser state
    for (size_t i = 0; i < 100; i++) {  // Reasonable limit to prevent infinite loops
        Token* token = parser_peek_ahead(parser, i);
        if (!token) {
            return false;  // Reached end
        }

        TokenType type = token->type;
        token_free(token);  // Free the token returned by parser_peek_ahead

        if (type == TOKEN_EOF || type == TOKEN_SEMICOLON) {
            return false;  // Reached end without finding 인
        }

        if (type == TOKEN_인) {
            return true;  // Found 인
        }

        // Stop at statement-ending keywords
        if (type == TOKEN_조회 ||
            type == TOKEN_수정 ||
            type == TOKEN_삭제) {
            return false;  // Reached end of statement without finding 인
        }
    }

    return false;  // Exceeded reasonable lookahead
}

/**
 * Parse Korean WHERE expression: <expression> 인
 * Returns: ASTNode* (WHERE expression tree, or NULL if no WHERE)
 */
static ASTNode* parse_korean_where_expression(Parser* parser) {
    // Korean syntax: <expression> 인 (postfix, not prefix)
    // Must parse expression FIRST, then check for 인 marker

    // Quick check: WHERE clauses must start with an identifier (column name)
    // If current token is a keyword like 모든, 것, 컬럼, etc., there's no WHERE
    TokenType current = parser_current_type(parser);
    if (current != TOKEN_IDENTIFIER &&
        current != TOKEN_INTEGER_LITERAL &&
        current != TOKEN_STRING_LITERAL) {
        return NULL;  // No WHERE clause
    }

    // Lookahead check: if there's no 인 ahead, there's no WHERE clause
    if (!has_인_ahead(parser)) {
        return NULL;  // No WHERE clause
    }

    // Try to parse WHERE expression
    ASTNode* expr = parse_korean_or_expression(parser);
    if (!expr) {
        return NULL;  // No WHERE clause or parse error
    }

    // Check for 인 marker
    if (!parser_match(parser, TOKEN_인)) {
        // No 인 found - this isn't a WHERE clause
        // Backtrack by freeing the parsed expression
        ast_free(expr);
        return NULL;
    }

    parser_advance(parser);  // Consume 인

    return expr;
}

/* ============================================================
 * JOIN Parser (Korean)
 * ============================================================ */

/**
 * Parse Korean JOIN ON condition.
 *
 * Grammar:
 *   <or_expression>로
 *
 * The "로" particle marks the condition as a JOIN condition
 * (vs "인" which marks WHERE conditions).
 *
 * Example: users.id = orders.user_id로
 * Example: users.id = orders.user_id AND orders.amount > 100로
 *
 * @param parser Parser state
 * @return ASTNode* representing the ON condition, or NULL on error
 */
static ASTNode* parse_korean_join_on_condition(Parser* parser) {
    // Parse condition expression (reuse existing expression parser)
    ASTNode* condition = parse_korean_or_expression(parser);

    if (!condition) {
        parser_error(parser, "Invalid JOIN condition expression");
        return NULL;
    }

    // Expect 로 or 으로 particle (method/instrument marker for JOIN)
    if (!parser_match(parser, TOKEN_로) && !parser_match(parser, TOKEN_으로)) {
        parser_error(parser, "Expected '로' or '으로' particle after JOIN condition");
        ast_free(condition);
        return NULL;
    }
    parser_advance(parser);  // Consume 로/으로

    return condition;
}

/**
 * Parse optional Korean JOIN clause(s).
 *
 * Grammar (4 variants):
 *   <table1>와 <table2>를 <condition>로 결합하여
 *   <table1>와 <table2>를 <condition>로 내부결합하여
 *   <table1>와 <table2>를 <condition>로 INNER JOIN하여
 *   <table1>와 <table2>를 <condition>로 JOIN하여
 *
 * Multiple JOINs (chaining):
 *   <table1>와 <table2>를 <cond1>로 결합하여
 *   <table1>와 <table3>를 <cond2>로 결합하여
 *
 * @param parser Parser state
 * @param primary_table Primary table name (for chaining)
 * @return JoinClauseNode* representing JOIN chain, or NULL if no JOIN
 */
static JoinClauseNode* parse_korean_join_clause(Parser* parser, const char* primary_table) {
    JoinClauseNode* join_chain = NULL;
    JoinClauseNode* last_join = NULL;

    // Loop to handle multiple JOINs
    while (true) {
        // Check for primary table reference (for chaining)
        if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
            // No more JOINs
            break;
        }

        // Should match primary table name
        const char* table1 = parser_current_value(parser);
        if (strcmp(table1, primary_table) != 0) {
            // Not a JOIN pattern, might be WHERE or column spec
            break;
        }

        // Lookahead: check if next token is 와/과 (conjunction)
        // If not, this is column list, not another JOIN
        Token* next_token = parser_peek_ahead(parser, 1);
        if (!next_token) {
            break;  // End of input
        }

        TokenType next_type = next_token->type;
        token_free(next_token);

        if (next_type != TOKEN_와 && next_type != TOKEN_과) {
            // Not a JOIN pattern - it's the column list
            break;
        }

        parser_advance(parser);  // Consume primary table

        // Consume 와 or 과 particle (we already verified it exists)
        if (!parser_match(parser, TOKEN_와) && !parser_match(parser, TOKEN_과)) {
            // This should never happen due to lookahead, but handle it anyway
            parser_error(parser, "Expected '와' or '과' particle after table name in JOIN");
            if (join_chain) ast_free((ASTNode*)join_chain);
            return NULL;
        }
        parser_advance(parser);  // Consume 와/과

        // Parse joined table name
        if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
            parser_error(parser, "Expected joined table name after '와' or '과'");
            if (join_chain) ast_free((ASTNode*)join_chain);
            return NULL;
        }

        char* joined_table = strdup(parser_current_value(parser));
        if (!joined_table) {
            parser_error(parser, "Memory allocation failed");
            if (join_chain) ast_free((ASTNode*)join_chain);
            return NULL;
        }
        parser_advance(parser);

        // Expect 를 or 을 particle (object marker)
        if (!parser_match(parser, TOKEN_를) && !parser_match(parser, TOKEN_을)) {
            parser_error(parser, "Expected '를' or '을' particle after joined table name");
            free(joined_table);
            if (join_chain) ast_free((ASTNode*)join_chain);
            return NULL;
        }
        parser_advance(parser);  // Consume 를/을

        // Parse ON condition (includes 로/으로 particle)
        ASTNode* on_condition = parse_korean_join_on_condition(parser);
        if (!on_condition) {
            free(joined_table);
            if (join_chain) ast_free((ASTNode*)join_chain);
            return NULL;
        }

        // Parse JOIN verb (4 variants)
        bool is_join_verb = false;

        // Variant 1: 결합하여 (TOKEN_결합 + TOKEN_하여)
        if (parser_match(parser, TOKEN_결합)) {
            parser_advance(parser);
            if (parser_match(parser, TOKEN_하여)) {
                parser_advance(parser);
                is_join_verb = true;
            }
        }
        // Variant 2: 내부결합하여 (TOKEN_내부결합 + TOKEN_하여)
        else if (parser_match(parser, TOKEN_내부결합)) {
            parser_advance(parser);
            if (parser_match(parser, TOKEN_하여)) {
                parser_advance(parser);
                is_join_verb = true;
            }
        }
        // Variant 3: INNER JOIN하여 (TOKEN_INNER + TOKEN_JOIN + TOKEN_하여)
        else if (parser_match(parser, TOKEN_INNER)) {
            parser_advance(parser);
            if (parser_match(parser, TOKEN_JOIN)) {
                parser_advance(parser);
                if (parser_match(parser, TOKEN_하여)) {
                    parser_advance(parser);
                    is_join_verb = true;
                }
            }
        }
        // Variant 4: JOIN하여 (TOKEN_JOIN + TOKEN_하여)
        else if (parser_match(parser, TOKEN_JOIN)) {
            parser_advance(parser);
            if (parser_match(parser, TOKEN_하여)) {
                parser_advance(parser);
                is_join_verb = true;
            }
        }

        if (!is_join_verb) {
            parser_error(parser, "Expected JOIN verb (결합하여/내부결합하여/INNER JOIN하여/JOIN하여)");
            free(joined_table);
            ast_free(on_condition);
            if (join_chain) ast_free((ASTNode*)join_chain);
            return NULL;
        }

        // Create JOIN clause node
        JoinClauseNode* join_node = join_clause_node_create(
            joined_table,
            on_condition
        );
        free(joined_table);  // join_clause_node_create copies it

        if (!join_node) {
            parser_error(parser, "Failed to create JOIN clause node");
            ast_free(on_condition);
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
 * UPDATE Parser (Korean)
 * ============================================================ */

static UpdateNode* parse_korean_update(Parser* parser, const char* table_name) {
    // table에서 column가 value인 것/컬럼의 target_column을 new_value로 수정

    char* table_name_copy = strdup(table_name);

    // Consume 에서
    if (parser_expect(parser, TOKEN_에서) != STATUS_SUCCESS) {
        free(table_name_copy);
        return NULL;
    }

    // Parse WHERE condition
    ASTNode* where = parse_korean_where_expression(parser);

    // Check for parsing errors
    if (parser_has_errors(parser)) {
        free(table_name_copy);
        if (where) ast_free(where);
        return NULL;
    }

    // Optional: 것 or 컬럼
    if (parser_match(parser, TOKEN_것) || parser_match(parser, TOKEN_컬럼)) {
        parser_advance(parser);
    }

    // Expect 의 (possessive)
    if (parser_expect(parser, TOKEN_의) != STATUS_SUCCESS) {
        free(table_name_copy);
        if (where) ast_free(where);
        return NULL;
    }

    // Get target column name
    if (parser_current_type(parser) != TOKEN_IDENTIFIER) {
        parser_error(parser, "Expected column name");
        free(table_name_copy);
        if (where) ast_free(where);
        return NULL;
    }
    char* column_name = strdup(parser_current_value(parser));
    if (!column_name) {
        free(table_name_copy);
        if (where) ast_free(where);
        return NULL;
    }
    parser_advance(parser);

    // Expect 을 or 를 (object particle)
    if (!parser_match(parser, TOKEN_을) && !parser_match(parser, TOKEN_를)) {
        parser_error(parser, "Expected 을 or 를");
        free(table_name_copy);
        free(column_name);
        if (where) ast_free(where);
        return NULL;
    }
    parser_advance(parser);

    // Parse new value
    Value* new_value = parse_single_value(parser);
    if (!new_value) {
        free(table_name_copy);
        free(column_name);
        if (where) ast_free(where);
        return NULL;
    }

    // Expect 로 or 으로 (direction particle)
    if (!parser_match(parser, TOKEN_로) && !parser_match(parser, TOKEN_으로)) {
        parser_error(parser, "Expected 로 or 으로");
        free(table_name_copy);
        free(column_name);
        if (where) ast_free(where);
        value_free(new_value);
        return NULL;
    }
    parser_advance(parser);

    // Expect 수정
    if (parser_expect(parser, TOKEN_수정) != STATUS_SUCCESS) {
        free(table_name_copy);
        free(column_name);
        if (where) ast_free(where);
        value_free(new_value);
        return NULL;
    }

    UpdateNode* node = update_node_create(table_name_copy, column_name, new_value, where);
    free(table_name_copy);
    free(column_name);

    return node;
}

/* ============================================================
 * DELETE Parser (Korean)
 * ============================================================ */

static DeleteNode* parse_korean_delete(Parser* parser, const char* table_name) {
    // table에서 column가 value인 것/컬럼 삭제

    char* table_name_copy = strdup(table_name);

    // Consume 에서
    if (parser_expect(parser, TOKEN_에서) != STATUS_SUCCESS) {
        free(table_name_copy);
        return NULL;
    }

    // Parse WHERE condition
    ASTNode* where = parse_korean_where_expression(parser);

    // Check for parsing errors
    if (parser_has_errors(parser)) {
        free(table_name_copy);
        if (where) ast_free(where);
        return NULL;
    }

    // Optional: 것 or 컬럼
    if (parser_match(parser, TOKEN_것) || parser_match(parser, TOKEN_컬럼)) {
        parser_advance(parser);
    }

    // Expect 삭제
    if (parser_expect(parser, TOKEN_삭제) != STATUS_SUCCESS) {
        free(table_name_copy);
        if (where) ast_free(where);
        return NULL;
    }

    DeleteNode* node = delete_node_create(table_name_copy, where);
    free(table_name_copy);

    return node;
}

/* ============================================================
 * Statement Type Detection Helper
 * ============================================================ */

static TokenType detect_korean_statement_type_after_에서(Parser* parser) {
    // After parsing "table에서", we need to determine if this is:
    // - SELECT: table에서 [condition인] columns 조회
    // - UPDATE: table에서 condition인 것/컬럼의 column을 value로 수정
    // - DELETE: table에서 condition인 것/컬럼 삭제
    //
    // Strategy: Scan ahead for the statement-ending keyword

    size_t lookahead = 0;
    const size_t MAX_LOOKAHEAD = 30;  // Increased to handle longer statements

    while (lookahead < MAX_LOOKAHEAD) {
        Token* token = parser_peek_ahead(parser, lookahead);
        if (!token || token->type == TOKEN_EOF || token->type == TOKEN_ERROR) {
            if (token) {
                token_free(token);
            }
            break;
        }

        TokenType type = token->type;
        token_free(token);  // Free the token after saving its type

        if (type == TOKEN_조회) {
            return TOKEN_SELECT;  // SELECT statement
        } else if (type == TOKEN_수정) {
            return TOKEN_UPDATE;  // UPDATE statement
        } else if (type == TOKEN_삭제) {
            // Need to distinguish between DROP TABLE (삭제) and DELETE (삭제)
            // In DROP TABLE: table 테이블 삭제
            // In DELETE: table에서 ... 삭제
            // Since we're already after 에서, this must be DELETE
            return TOKEN_DELETE;  // DELETE statement
        }

        lookahead++;
    }

    // Default to SELECT if we can't determine
    return TOKEN_SELECT;
}

/* ============================================================
 * Main Entry Point
 * ============================================================ */

ASTNode* parse_korean_statement(Parser* parser) {
    // Korean SQL detection requires looking at second token
    // to determine statement type
    // Pattern: <table_name> <keyword> ...
    //
    // NOTE: For INDEX DDL (P5.2), we support English-style CREATE/DROP syntax
    // with Korean keywords (생성 인덱스, 삭제 인덱스) for simplicity

    TokenType current = parser_current_type(parser);

    // Handle CREATE/DROP INDEX with Korean keywords
    if (current == TOKEN_생성 || current == TOKEN_삭제) {
        Token* next = parser_peek_ahead(parser, 1);
        if (next && next->type == TOKEN_인덱스) {
            ASTNode* result = NULL;
            if (current == TOKEN_생성) {
                result = (ASTNode*)parse_korean_create_index(parser);
            } else {
                result = (ASTNode*)parse_korean_drop_index(parser);
            }
            // P5.5: Free peeked token to prevent memory leak
            token_free(next);
            return result;
        }
        // P5.5: Free peeked token even if not INDEX
        if (next) token_free(next);
    }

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
        // <table>에서 ... -> SELECT/UPDATE/DELETE (need to look ahead)
        TokenType stmt_type = detect_korean_statement_type_after_에서(parser);

        if (stmt_type == TOKEN_UPDATE) {
            result = (ASTNode*)parse_korean_update(parser, table_name_copy);
        } else if (stmt_type == TOKEN_DELETE) {
            result = (ASTNode*)parse_korean_delete(parser, table_name_copy);
        } else {
            // Default to SELECT
            result = (ASTNode*)parse_korean_select(parser, table_name_copy);
        }
    } else {
        parser_error(parser, "Unknown Korean statement type");
        free(table_name_copy);
        return NULL;
    }

    free(table_name_copy);
    return result;
}
