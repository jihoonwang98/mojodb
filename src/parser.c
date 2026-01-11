#define _POSIX_C_SOURCE 200809L
#include "../include/parser.h"
#include "../include/tokenizer.h"
#include "../include/ast.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================
 * Forward Declarations (to be implemented in P2.5-P2.7)
 * ============================================================ */

// These will be implemented in parser_english.c and parser_korean.c
// For P2.4, we'll provide stub implementations
ASTNode* parse_english_statement(Parser* parser);
ASTNode* parse_korean_statement(Parser* parser);

/* ============================================================
 * Parser Initialization and Cleanup
 * ============================================================ */

Status parser_init(const char* sql_input, Parser** parser_out) {
    if (!sql_input || !parser_out) {
        return STATUS_ERROR;
    }

    Parser* parser = malloc(sizeof(Parser));
    if (!parser) {
        return STATUS_ERROR;
    }

    // Initialize tokenizer
    Status status = tokenizer_init(sql_input, &parser->tokenizer);
    if (status != STATUS_SUCCESS) {
        free(parser);
        return STATUS_ERROR;
    }

    // Get first token
    parser->current_token = tokenizer_next_token(parser->tokenizer);
    if (!parser->current_token) {
        tokenizer_free(parser->tokenizer);
        free(parser);
        return STATUS_ERROR;
    }

    // Initialize error tracking
    parser->errors = NULL;
    parser->error_count = 0;
    parser->error_capacity = 0;

    *parser_out = parser;
    return STATUS_SUCCESS;
}

void parser_free(Parser* parser) {
    if (!parser) return;

    // Free tokenizer
    if (parser->tokenizer) {
        tokenizer_free(parser->tokenizer);
    }

    // Free current token
    if (parser->current_token) {
        token_free(parser->current_token);
    }

    // Free errors
    if (parser->errors) {
        for (size_t i = 0; i < parser->error_count; i++) {
            if (parser->errors[i]) {
                if (parser->errors[i]->message) {
                    free(parser->errors[i]->message);
                }
                free(parser->errors[i]);
            }
        }
        free(parser->errors);
    }

    free(parser);
}

/* ============================================================
 * Main Parsing Function
 * ============================================================ */

ASTNode* parser_parse(Parser* parser) {
    if (!parser || !parser->current_token) {
        return NULL;
    }

    TokenType first_type = parser->current_token->type;

    // Language detection based on first token
    if (first_type == TOKEN_SELECT || first_type == TOKEN_INSERT ||
        first_type == TOKEN_CREATE || first_type == TOKEN_DROP) {
        // English SQL: starts with verb
        return parse_english_statement(parser);
    } else if (first_type == TOKEN_IDENTIFIER) {
        // Korean SQL: starts with table name (identifier)
        return parse_korean_statement(parser);
    } else if (first_type == TOKEN_EOF) {
        // Empty input
        parser_error(parser, "Empty statement");
        return NULL;
    } else {
        // Unknown statement type
        parser_error(parser, "Unknown statement type");
        return NULL;
    }
}

/* ============================================================
 * Token Management
 * ============================================================ */

Status parser_advance(Parser* parser) {
    if (!parser || !parser->tokenizer) {
        return STATUS_ERROR;
    }

    // Free current token
    if (parser->current_token) {
        token_free(parser->current_token);
    }

    // Get next token
    parser->current_token = tokenizer_next_token(parser->tokenizer);
    if (!parser->current_token) {
        return STATUS_ERROR;
    }

    return STATUS_SUCCESS;
}

Status parser_expect(Parser* parser, TokenType expected) {
    if (!parser || !parser->current_token) {
        return STATUS_ERROR;
    }

    if (parser->current_token->type != expected) {
        // Generate error message
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg),
                 "Expected token type %d, but got %d",
                 expected, parser->current_token->type);
        parser_error(parser, error_msg);
        return STATUS_ERROR;
    }

    // Token matched, advance to next
    return parser_advance(parser);
}

TokenType parser_current_type(Parser* parser) {
    if (!parser || !parser->current_token) {
        return TOKEN_EOF;
    }
    return parser->current_token->type;
}

bool parser_match(Parser* parser, TokenType type) {
    if (!parser || !parser->current_token) {
        return false;
    }
    return parser->current_token->type == type;
}

const char* parser_current_value(Parser* parser) {
    if (!parser || !parser->current_token) {
        return NULL;
    }
    return parser->current_token->value;
}

/* ============================================================
 * Error Handling
 * ============================================================ */

Status parser_error(Parser* parser, const char* message) {
    if (!parser || !message) {
        return STATUS_ERROR;
    }

    // Expand error array if needed
    if (parser->error_count >= parser->error_capacity) {
        size_t new_capacity = parser->error_capacity == 0 ? 4 : parser->error_capacity * 2;
        ParserError** new_errors = realloc(parser->errors, new_capacity * sizeof(ParserError*));
        if (!new_errors) {
            return STATUS_ERROR;
        }
        parser->errors = new_errors;
        parser->error_capacity = new_capacity;
    }

    // Create error
    ParserError* error = malloc(sizeof(ParserError));
    if (!error) {
        return STATUS_ERROR;
    }

    error->message = strdup(message);
    if (!error->message) {
        free(error);
        return STATUS_ERROR;
    }

    // For now, set line and column to 0 (will be enhanced later with token position)
    error->line = 0;
    error->column = 0;

    parser->errors[parser->error_count] = error;
    parser->error_count++;

    return STATUS_ERROR;
}

bool parser_has_errors(Parser* parser) {
    if (!parser) {
        return false;
    }
    return parser->error_count > 0;
}

char* parser_get_errors(Parser* parser) {
    if (!parser || parser->error_count == 0) {
        return NULL;
    }

    // Calculate total size needed
    size_t total_size = 0;
    for (size_t i = 0; i < parser->error_count; i++) {
        if (parser->errors[i] && parser->errors[i]->message) {
            // "Error: <message>\n"
            total_size += strlen(parser->errors[i]->message) + 10;
        }
    }
    total_size += 1; // null terminator

    // Allocate buffer
    char* result = malloc(total_size);
    if (!result) {
        return NULL;
    }

    // Build error string
    result[0] = '\0';
    for (size_t i = 0; i < parser->error_count; i++) {
        if (parser->errors[i] && parser->errors[i]->message) {
            strcat(result, "Error: ");
            strcat(result, parser->errors[i]->message);
            strcat(result, "\n");
        }
    }

    return result;
}

/* ============================================================
 * Stub Implementations (to be replaced in P2.5-P2.7)
 * ============================================================ */

ASTNode* parse_english_statement(Parser* parser) {
    // Stub implementation for P2.4
    // This will be properly implemented in P2.5-P2.7
    (void)parser; // Suppress unused parameter warning
    return NULL;
}

ASTNode* parse_korean_statement(Parser* parser) {
    // Stub implementation for P2.4
    // This will be properly implemented in P2.5-P2.7
    (void)parser; // Suppress unused parameter warning
    return NULL;
}
