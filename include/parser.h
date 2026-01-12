#ifndef MOJODB_PARSER_H
#define MOJODB_PARSER_H

#include "common.h"
#include "tokenizer.h"
#include "ast.h"

/*
 * MojoDB SQL Parser
 *
 * Supports bilingual SQL parsing (English + Korean).
 * Language detection happens automatically based on first token.
 */

/* ============================================================
 * Parser Error Structure
 * ============================================================ */

typedef struct {
    char* message;             // Error message (dynamically allocated)
    size_t line;               // Line number where error occurred
    size_t column;             // Column number where error occurred
} ParserError;

/* ============================================================
 * Parser Structure
 * ============================================================ */

typedef struct {
    Tokenizer* tokenizer;      // Tokenizer instance
    Token* current_token;      // Current token being processed
    ParserError** errors;      // Array of errors
    size_t error_count;        // Number of errors
    size_t error_capacity;     // Capacity of errors array
} Parser;

/* ============================================================
 * Parser Initialization and Cleanup
 * ============================================================ */

/**
 * Initialize parser with SQL input.
 *
 * @param sql_input SQL input string (UTF-8 encoded)
 * @param parser_out Output parameter for parser
 * @return STATUS_SUCCESS on success, error code otherwise
 */
Status parser_init(const char* sql_input, Parser** parser_out);

/**
 * Free parser resources.
 *
 * @param parser Parser to free
 */
void parser_free(Parser* parser);

/* ============================================================
 * Main Parsing Function
 * ============================================================ */

/**
 * Parse SQL input and generate AST.
 *
 * This function detects the language (English/Korean) automatically
 * based on the first token and routes to the appropriate parser.
 *
 * English SQL: starts with verb (SELECT, INSERT, CREATE, DROP)
 * Korean SQL: starts with identifier (table name)
 *
 * @param parser Parser instance
 * @return AST node (caller must free with ast_free), or NULL on error
 */
ASTNode* parser_parse(Parser* parser);

/* ============================================================
 * Token Management
 * ============================================================ */

/**
 * Advance to next token.
 *
 * Frees the current token and fetches the next one from tokenizer.
 *
 * @param parser Parser instance
 * @return STATUS_SUCCESS on success, error code otherwise
 */
Status parser_advance(Parser* parser);

/**
 * Expect a specific token type.
 *
 * If current token matches expected type, advances to next token.
 * Otherwise, adds an error and returns failure.
 *
 * @param parser Parser instance
 * @param expected Expected token type
 * @return STATUS_SUCCESS if matched, error code otherwise
 */
Status parser_expect(Parser* parser, TokenType expected);

/**
 * Peek at current token type without consuming it.
 *
 * @param parser Parser instance
 * @return Current token type, or TOKEN_EOF if no current token
 */
TokenType parser_current_type(Parser* parser);

/**
 * Check if current token matches a specific type.
 *
 * @param parser Parser instance
 * @param type Token type to check
 * @return true if matched, false otherwise
 */
bool parser_match(Parser* parser, TokenType type);

/**
 * Get current token value (for identifiers and literals).
 *
 * @param parser Parser instance
 * @return Token value, or NULL if no value
 */
const char* parser_current_value(Parser* parser);

/**
 * Peek ahead at a token without consuming it.
 *
 * @param parser Parser instance
 * @param lookahead Number of tokens to look ahead (0 = current token)
 * @return Token at lookahead position (caller must NOT free), or NULL if out of bounds
 */
Token* parser_peek_ahead(Parser* parser, size_t lookahead);

/* ============================================================
 * Error Handling
 * ============================================================ */

/**
 * Add a parser error.
 *
 * @param parser Parser instance
 * @param message Error message (will be copied)
 * @return STATUS_ERROR
 */
Status parser_error(Parser* parser, const char* message);

/**
 * Check if parser has errors.
 *
 * @param parser Parser instance
 * @return true if parser has any errors
 */
bool parser_has_errors(Parser* parser);

/**
 * Get parser errors as formatted string.
 *
 * @param parser Parser instance
 * @return Formatted error string (caller must free), or NULL if no errors
 */
char* parser_get_errors(Parser* parser);

/* ============================================================
 * Language-Specific Parsers (Forward Declarations)
 * ============================================================ */

/**
 * Parse English SQL statement.
 *
 * Called by parser_parse() when first token is a SQL verb.
 * Implementation in parser_english.c (P2.5-P2.7).
 *
 * @param parser Parser instance
 * @return AST node, or NULL on error
 */
ASTNode* parse_english_statement(Parser* parser);

/**
 * Parse Korean SQL statement.
 *
 * Called by parser_parse() when first token is an identifier.
 * Implementation in parser_korean.c (P2.5-P2.7).
 *
 * @param parser Parser instance
 * @return AST node, or NULL on error
 */
ASTNode* parse_korean_statement(Parser* parser);

#endif /* MOJODB_PARSER_H */
