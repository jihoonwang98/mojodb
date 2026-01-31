#ifndef MOJODB_TOKENIZER_H
#define MOJODB_TOKENIZER_H

#include "common.h"

/*
 * MojoDB SQL Tokenizer
 *
 * Supports bilingual SQL tokenization:
 * - English SQL keywords (SELECT, INSERT, CREATE, etc.)
 * - Korean SQL keywords (조회, 삽입, 생성, etc.)
 * - UTF-8 identifiers (한글 테이블명, 컬럼명)
 * - UTF-8 string literals (한글 문자열)
 */

/* ============================================================
 * Token Types
 * ============================================================ */

typedef enum {
    /* Meta tokens */
    TOKEN_EOF,
    TOKEN_ERROR,

    /* Literals */
    TOKEN_INTEGER_LITERAL,     // 123, 456
    TOKEN_STRING_LITERAL,      // 'text', '한글'
    TOKEN_IDENTIFIER,          // table_name, column_name, 테이블명, 컬럼명

    /* English SQL keywords */
    TOKEN_SELECT,              // SELECT
    TOKEN_INSERT,              // INSERT
    TOKEN_CREATE,              // CREATE
    TOKEN_DROP,                // DROP
    TOKEN_TABLE,               // TABLE
    TOKEN_FROM,                // FROM
    TOKEN_WHERE,               // WHERE
    TOKEN_VALUES,              // VALUES
    TOKEN_PRIMARY,             // PRIMARY
    TOKEN_KEY,                 // KEY
    TOKEN_INTO,                // INTO
    TOKEN_UPDATE,              // UPDATE
    TOKEN_DELETE,              // DELETE
    TOKEN_SET,                 // SET
    TOKEN_AND,                 // AND
    TOKEN_OR,                  // OR
    TOKEN_그리고,              // AND (Korean)
    TOKEN_또는,                // OR (Korean)

    /* English JOIN keywords (used in both English and Korean SQL) */
    TOKEN_JOIN,                // JOIN
    TOKEN_INNER,               // INNER
    TOKEN_ON,                  // ON

    /* English INDEX keywords */
    TOKEN_INDEX,               // INDEX
    TOKEN_UNIQUE,              // UNIQUE

    /* Korean JOIN keywords */
    TOKEN_결합,                // "결합" - generic join verb
    TOKEN_내부결합,            // "내부결합" - explicit INNER join
    TOKEN_하여,                // "하여" - connective ending

    /* Korean conjunction particles */
    TOKEN_와,                  // conjunction after vowel
    TOKEN_과,                  // conjunction after consonant

    /* Korean verbs (동사) */
    TOKEN_조회,                // SELECT
    TOKEN_삽입,                // INSERT
    TOKEN_생성,                // CREATE
    TOKEN_삭제,                // DROP
    TOKEN_수정,                // UPDATE

    /* Korean particles (조사) */
    TOKEN_에서,                // FROM (테이블에서)
    TOKEN_에,                  // INTO (테이블에)
    TOKEN_인,                  // WHERE marker (조건인)
    TOKEN_것,                  // thing/row reference (optional marker)
    TOKEN_의,                  // possessive particle (것의, 컬럼의)
    TOKEN_을,                  // object particle (컬럼을)
    TOKEN_를,                  // object particle alternative (것를)
    TOKEN_로,                  // direction particle after vowel (Alice로)
    TOKEN_으로,                // direction particle after consonant (Bob으로)
    TOKEN_가,                  // subject particle for WHERE (컬럼가)

    /* Korean nouns (명사) */
    TOKEN_테이블,              // TABLE
    TOKEN_컬럼,                // COLUMN
    TOKEN_모든,                // ALL
    TOKEN_전체,                // ALL (별칭)
    TOKEN_모두,                // ALL (별칭)
    TOKEN_값,                  // VALUES
    TOKEN_조건,                // WHERE (alternative)

    /* English data types */
    TOKEN_TYPE_INTEGER,        // INTEGER
    TOKEN_TYPE_TEXT,           // TEXT

    /* Korean data types (타입) */
    TOKEN_정수,                // INTEGER
    TOKEN_문자열,              // TEXT

    /* Korean constraints (제약조건) */
    TOKEN_기본,                // PRIMARY
    TOKEN_주요,                // PRIMARY (별칭)
    TOKEN_키,                  // KEY

    /* Korean INDEX keywords */
    TOKEN_인덱스,              // INDEX
    TOKEN_유일,                // UNIQUE

    /* Operators */
    TOKEN_ASTERISK,            // *
    TOKEN_COMMA,               // ,
    TOKEN_SEMICOLON,           // ;
    TOKEN_LPAREN,              // (
    TOKEN_RPAREN,              // )
    TOKEN_EQUALS,              // =
    TOKEN_GT,                  // >
    TOKEN_LT,                  // <
    TOKEN_NE,                  // !=
    TOKEN_GE,                  // >=
    TOKEN_LE,                  // <=
    TOKEN_DOT,                 // . (for table.column syntax)
} TokenType;

/* ============================================================
 * Token Structure
 * ============================================================ */

typedef struct {
    TokenType type;            // Token type
    char* value;               // Token value (for identifiers, literals)
    size_t line;               // Line number (for error reporting)
    size_t column;             // Column number (for error reporting)
} Token;

/* ============================================================
 * Tokenizer Structure
 * ============================================================ */

typedef struct {
    const char* input;         // SQL input string
    size_t pos;                // Current byte position in input
    size_t line;               // Current line number
    size_t column;             // Current column number
} Tokenizer;

/* ============================================================
 * Public API
 * ============================================================ */

/**
 * Initialize tokenizer with SQL input string.
 *
 * @param input SQL input string (must be UTF-8 encoded)
 * @param tokenizer_out Output parameter for tokenizer
 * @return STATUS_SUCCESS on success, error code otherwise
 */
Status tokenizer_init(const char* input, Tokenizer** tokenizer_out);

/**
 * Get the next token from the input.
 *
 * @param tokenizer Tokenizer instance
 * @return Next token (caller must free with token_free)
 */
Token* tokenizer_next_token(Tokenizer* tokenizer);

/**
 * Peek at the next token without consuming it.
 *
 * @param tokenizer Tokenizer instance
 * @return Next token (caller must free with token_free)
 */
Token* tokenizer_peek_token(Tokenizer* tokenizer);

/**
 * Free a token.
 *
 * @param token Token to free
 */
void token_free(Token* token);

/**
 * Free the tokenizer.
 *
 * @param tokenizer Tokenizer to free
 */
void tokenizer_free(Tokenizer* tokenizer);

/**
 * Get token type name (for debugging).
 *
 * @param type Token type
 * @return Token type name as string
 */
const char* token_type_name(TokenType type);

#endif /* MOJODB_TOKENIZER_H */
