#define _POSIX_C_SOURCE 200809L
#include "../include/tokenizer.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ============================================================
 * Keyword Mapping Table
 * ============================================================ */

typedef struct {
    const char* keyword;
    TokenType token_type;
} KeywordMapping;

static const KeywordMapping KEYWORDS[] = {
    /* English keywords (case-insensitive) */
    {"SELECT",  TOKEN_SELECT},
    {"INSERT",  TOKEN_INSERT},
    {"CREATE",  TOKEN_CREATE},
    {"DROP",    TOKEN_DROP},
    {"TABLE",   TOKEN_TABLE},
    {"FROM",    TOKEN_FROM},
    {"WHERE",   TOKEN_WHERE},
    {"VALUES",  TOKEN_VALUES},
    {"PRIMARY", TOKEN_PRIMARY},
    {"KEY",     TOKEN_KEY},
    {"INTO",    TOKEN_INTO},
    {"UPDATE",  TOKEN_UPDATE},
    {"DELETE",  TOKEN_DELETE},
    {"SET",     TOKEN_SET},
    {"AND",     TOKEN_AND},
    {"OR",      TOKEN_OR},
    {"INNER",   TOKEN_INNER},
    {"JOIN",    TOKEN_JOIN},
    {"ON",      TOKEN_ON},

    /* English INDEX keywords */
    {"INDEX",   TOKEN_INDEX},
    {"UNIQUE",  TOKEN_UNIQUE},

    /* Korean logical operators */
    {"그리고",  TOKEN_그리고},
    {"또는",    TOKEN_또는},

    /* Korean JOIN keywords */
    {"결합",    TOKEN_결합},
    {"내부결합", TOKEN_내부결합},
    {"하여",    TOKEN_하여},
    {"와",      TOKEN_와},
    {"과",      TOKEN_과},

    /* English data types */
    {"INTEGER", TOKEN_TYPE_INTEGER},
    {"TEXT",    TOKEN_TYPE_TEXT},

    /* Korean verbs (동사) */
    {"조회",    TOKEN_조회},
    {"삽입",    TOKEN_삽입},
    {"생성",    TOKEN_생성},
    {"삭제",    TOKEN_삭제},
    {"수정",    TOKEN_수정},

    /* Korean particles (조사) */
    {"에서",    TOKEN_에서},
    {"에",      TOKEN_에},
    {"인",      TOKEN_인},
    {"것",      TOKEN_것},
    {"의",      TOKEN_의},
    {"을",      TOKEN_을},
    {"를",      TOKEN_를},
    {"으로",    TOKEN_으로},
    {"로",      TOKEN_로},
    {"가",      TOKEN_가},

    /* Korean nouns (명사) */
    {"테이블",  TOKEN_테이블},
    {"컬럼",    TOKEN_컬럼},
    {"모든",    TOKEN_모든},
    {"전체",    TOKEN_전체},
    {"모두",    TOKEN_모두},
    {"값",      TOKEN_값},
    {"조건",    TOKEN_조건},

    /* Korean data types */
    {"정수",    TOKEN_정수},
    {"문자열",  TOKEN_문자열},

    /* Korean constraints */
    {"기본",    TOKEN_기본},
    {"주요",    TOKEN_주요},
    {"키",      TOKEN_키},

    /* Korean INDEX keywords */
    {"인덱스",  TOKEN_인덱스},
    {"유일",    TOKEN_유일},

    {NULL,      TOKEN_EOF}
};

/* ============================================================
 * Helper Functions
 * ============================================================ */

/**
 * Convert ASCII string to uppercase for case-insensitive keyword matching.
 */
static char* to_uppercase(const char* str) {
    size_t len = strlen(str);
    char* upper = malloc(len + 1);
    if (!upper) return NULL;

    for (size_t i = 0; i < len; i++) {
        upper[i] = (char)toupper((unsigned char)str[i]);
    }
    upper[len] = '\0';
    return upper;
}

/**
 * Look up keyword in the mapping table.
 * Returns corresponding TokenType or TOKEN_IDENTIFIER if not found.
 */
static TokenType lookup_keyword(const char* str) {
    // For ASCII keywords, do case-insensitive comparison
    bool is_ascii = true;
    for (const char* p = str; *p; p++) {
        if ((unsigned char)*p >= 0x80) {
            is_ascii = false;
            break;
        }
    }

    if (is_ascii) {
        char* upper = to_uppercase(str);
        if (!upper) return TOKEN_IDENTIFIER;

        for (int i = 0; KEYWORDS[i].keyword != NULL; i++) {
            if (strcmp(upper, KEYWORDS[i].keyword) == 0) {
                free(upper);
                return KEYWORDS[i].token_type;
            }
        }
        free(upper);
    } else {
        // For non-ASCII (Korean), do exact comparison (case-sensitive)
        for (int i = 0; KEYWORDS[i].keyword != NULL; i++) {
            if (strcmp(str, KEYWORDS[i].keyword) == 0) {
                return KEYWORDS[i].token_type;
            }
        }
    }

    return TOKEN_IDENTIFIER;
}

/**
 * Check if character is whitespace.
 */
static bool is_whitespace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

/**
 * Skip whitespace characters.
 */
static void skip_whitespace(Tokenizer* tokenizer) {
    while (tokenizer->input[tokenizer->pos] != '\0' &&
           is_whitespace(tokenizer->input[tokenizer->pos])) {
        if (tokenizer->input[tokenizer->pos] == '\n') {
            tokenizer->line++;
            tokenizer->column = 1;
        } else {
            tokenizer->column++;
        }
        tokenizer->pos++;
    }
}

/**
 * Create a new token.
 */
static Token* create_token(TokenType type, const char* value, size_t line, size_t column) {
    Token* token = malloc(sizeof(Token));
    if (!token) return NULL;

    token->type = type;
    token->line = line;
    token->column = column;

    if (value) {
        token->value = strdup(value);
        if (!token->value) {
            free(token);
            return NULL;
        }
    } else {
        token->value = NULL;
    }

    return token;
}

/* ============================================================
 * Token Parsing Functions
 * ============================================================ */

/**
 * Check if the input at current position starts with a Korean keyword.
 * Returns the length of the keyword if found, 0 otherwise.
 */
static size_t starts_with_korean_keyword(const char* input, size_t pos) {
    const char* str = &input[pos];

    // Check each Korean keyword
    for (int i = 0; KEYWORDS[i].keyword != NULL; i++) {
        const char* keyword = KEYWORDS[i].keyword;

        // Skip ASCII keywords
        if ((unsigned char)keyword[0] < 0x80) {
            continue;
        }

        // Check if input starts with this Korean keyword
        size_t kw_len = strlen(keyword);
        if (strncmp(str, keyword, kw_len) == 0) {
            // Make sure the keyword is not followed by more Korean characters
            // (to avoid matching "에서" in "에서울")
            unsigned char next_byte = (unsigned char)str[kw_len];
            if (next_byte == '\0' || next_byte < 0x80 ||
                !utf8_is_alnum(&str[kw_len])) {
                return kw_len;
            }
        }
    }

    return 0;
}

/**
 * Parse an identifier or keyword.
 */
static Token* parse_identifier(Tokenizer* tokenizer) {
    size_t start = tokenizer->pos;
    size_t start_column = tokenizer->column;
    const char* input = tokenizer->input;

    // First character must be alpha or underscore (UTF-8 aware)
    if (!utf8_is_alpha(&input[start])) {
        return create_token(TOKEN_ERROR, "Invalid identifier start",
                          tokenizer->line, start_column);
    }

    // Check if the input starts with a Korean keyword FIRST
    size_t kw_len = starts_with_korean_keyword(input, start);
    if (kw_len > 0) {
        // Extract and return the keyword token
        char* keyword = malloc(kw_len + 1);
        if (!keyword) {
            return create_token(TOKEN_ERROR, "Out of memory",
                              tokenizer->line, start_column);
        }
        memcpy(keyword, &input[start], kw_len);
        keyword[kw_len] = '\0';

        TokenType type = lookup_keyword(keyword);
        free(keyword);

        // Advance tokenizer position
        for (size_t i = 0; i < kw_len; ) {
            int char_size = utf8_char_size((unsigned char)input[start + i]);
            i += char_size;
            tokenizer->column++;
        }
        tokenizer->pos += kw_len;

        return create_token(type, NULL, tokenizer->line, start_column);
    }

    // Skip first character
    int char_size = utf8_char_size((unsigned char)input[start]);
    tokenizer->pos += char_size;
    tokenizer->column++;

    // Continue with alphanumeric characters, but stop at Korean keywords
    while (input[tokenizer->pos] != '\0' &&
           utf8_is_alnum(&input[tokenizer->pos])) {
        // Check if a Korean keyword starts at current position
        size_t kw_len = starts_with_korean_keyword(input, tokenizer->pos);
        if (kw_len > 0) {
            // Stop here, the keyword will be tokenized next
            break;
        }

        char_size = utf8_char_size((unsigned char)input[tokenizer->pos]);
        tokenizer->pos += char_size;
        tokenizer->column++;
    }

    // Extract identifier string
    size_t len = tokenizer->pos - start;
    char* identifier = malloc(len + 1);
    if (!identifier) {
        return create_token(TOKEN_ERROR, "Out of memory",
                          tokenizer->line, start_column);
    }
    memcpy(identifier, &input[start], len);
    identifier[len] = '\0';

    // Check if it's a keyword
    TokenType type = lookup_keyword(identifier);

    Token* token = create_token(type,
                               type == TOKEN_IDENTIFIER ? identifier : NULL,
                               tokenizer->line, start_column);
    free(identifier);
    return token;
}

/**
 * Parse an integer literal.
 */
static Token* parse_integer(Tokenizer* tokenizer) {
    size_t start = tokenizer->pos;
    size_t start_column = tokenizer->column;
    const char* input = tokenizer->input;

    while (input[tokenizer->pos] != '\0' &&
           isdigit((unsigned char)input[tokenizer->pos])) {
        tokenizer->pos++;
        tokenizer->column++;
    }

    size_t len = tokenizer->pos - start;
    char* number = malloc(len + 1);
    if (!number) {
        return create_token(TOKEN_ERROR, "Out of memory",
                          tokenizer->line, start_column);
    }
    memcpy(number, &input[start], len);
    number[len] = '\0';

    Token* token = create_token(TOKEN_INTEGER_LITERAL, number,
                               tokenizer->line, start_column);
    free(number);
    return token;
}

/**
 * Parse a string literal ('...')
 */
static Token* parse_string(Tokenizer* tokenizer) {
    size_t start_column = tokenizer->column;
    const char* input = tokenizer->input;

    // Skip opening quote
    tokenizer->pos++;
    tokenizer->column++;

    size_t start = tokenizer->pos;

    // Find closing quote
    while (input[tokenizer->pos] != '\0' &&
           input[tokenizer->pos] != '\'') {
        if (input[tokenizer->pos] == '\n') {
            tokenizer->line++;
            tokenizer->column = 1;
        } else {
            int char_size = utf8_char_size((unsigned char)input[tokenizer->pos]);
            tokenizer->pos += char_size;
            tokenizer->column++;
            continue;
        }
        tokenizer->pos++;
    }

    if (input[tokenizer->pos] == '\0') {
        return create_token(TOKEN_ERROR, "Unterminated string literal",
                          tokenizer->line, start_column);
    }

    // Extract string content (without quotes)
    size_t len = tokenizer->pos - start;
    char* string = malloc(len + 1);
    if (!string) {
        return create_token(TOKEN_ERROR, "Out of memory",
                          tokenizer->line, start_column);
    }
    memcpy(string, &input[start], len);
    string[len] = '\0';

    // Skip closing quote
    tokenizer->pos++;
    tokenizer->column++;

    Token* token = create_token(TOKEN_STRING_LITERAL, string,
                               tokenizer->line, start_column);
    free(string);
    return token;
}

/**
 * Parse a single-character or multi-character operator.
 */
static Token* parse_operator(Tokenizer* tokenizer) {
    size_t start_column = tokenizer->column;
    const char* input = tokenizer->input;
    char current = input[tokenizer->pos];
    char next = input[tokenizer->pos + 1];

    TokenType type;

    // Two-character operators
    if (current == '!' && next == '=') {
        type = TOKEN_NE;
        tokenizer->pos += 2;
        tokenizer->column += 2;
    } else if (current == '>' && next == '=') {
        type = TOKEN_GE;
        tokenizer->pos += 2;
        tokenizer->column += 2;
    } else if (current == '<' && next == '=') {
        type = TOKEN_LE;
        tokenizer->pos += 2;
        tokenizer->column += 2;
    }
    // Single-character operators
    else {
        switch (current) {
            case '*': type = TOKEN_ASTERISK; break;
            case ',': type = TOKEN_COMMA; break;
            case ';': type = TOKEN_SEMICOLON; break;
            case '(': type = TOKEN_LPAREN; break;
            case ')': type = TOKEN_RPAREN; break;
            case '=': type = TOKEN_EQUALS; break;
            case '>': type = TOKEN_GT; break;
            case '<': type = TOKEN_LT; break;
            case '.': type = TOKEN_DOT; break;
            default:
                type = TOKEN_ERROR;
                break;
        }
        tokenizer->pos++;
        tokenizer->column++;
    }

    return create_token(type, NULL, tokenizer->line, start_column);
}

/* ============================================================
 * Public API Implementation
 * ============================================================ */

Status tokenizer_init(const char* input, Tokenizer** tokenizer_out) {
    if (!input || !tokenizer_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    Tokenizer* tokenizer = malloc(sizeof(Tokenizer));
    if (!tokenizer) {
        return STATUS_NO_MEMORY;
    }

    tokenizer->input = input;
    tokenizer->pos = 0;
    tokenizer->line = 1;
    tokenizer->column = 1;

    *tokenizer_out = tokenizer;
    return STATUS_SUCCESS;
}

Token* tokenizer_next_token(Tokenizer* tokenizer) {
    if (!tokenizer) {
        return create_token(TOKEN_ERROR, "NULL tokenizer", 0, 0);
    }

    skip_whitespace(tokenizer);

    const char* input = tokenizer->input;
    size_t pos = tokenizer->pos;

    // End of input
    if (input[pos] == '\0') {
        return create_token(TOKEN_EOF, NULL, tokenizer->line, tokenizer->column);
    }

    unsigned char current = (unsigned char)input[pos];

    // Integer literal
    if (isdigit(current)) {
        return parse_integer(tokenizer);
    }

    // String literal
    if (current == '\'') {
        return parse_string(tokenizer);
    }

    // Identifier or keyword
    if (utf8_is_alpha(&input[pos])) {
        return parse_identifier(tokenizer);
    }

    // Operators and punctuation
    if (current == '*' || current == ',' || current == ';' ||
        current == '(' || current == ')' || current == '=' ||
        current == '>' || current == '<' || current == '!' ||
        current == '.') {
        return parse_operator(tokenizer);
    }

    // Unknown character
    tokenizer->pos++;
    tokenizer->column++;
    return create_token(TOKEN_ERROR, "Unknown character",
                       tokenizer->line, tokenizer->column - 1);
}

Token* tokenizer_peek_token(Tokenizer* tokenizer) {
    if (!tokenizer) {
        return create_token(TOKEN_ERROR, "NULL tokenizer", 0, 0);
    }

    // Save current state
    size_t saved_pos = tokenizer->pos;
    size_t saved_line = tokenizer->line;
    size_t saved_column = tokenizer->column;

    // Get next token
    Token* token = tokenizer_next_token(tokenizer);

    // Restore state
    tokenizer->pos = saved_pos;
    tokenizer->line = saved_line;
    tokenizer->column = saved_column;

    return token;
}

void token_free(Token* token) {
    if (!token) return;

    if (token->value) {
        free(token->value);
    }
    free(token);
}

void tokenizer_free(Tokenizer* tokenizer) {
    if (!tokenizer) return;
    free(tokenizer);
}

const char* token_type_name(TokenType type) {
    switch (type) {
        case TOKEN_EOF: return "EOF";
        case TOKEN_ERROR: return "ERROR";

        case TOKEN_INTEGER_LITERAL: return "INTEGER_LITERAL";
        case TOKEN_STRING_LITERAL: return "STRING_LITERAL";
        case TOKEN_IDENTIFIER: return "IDENTIFIER";

        case TOKEN_SELECT: return "SELECT";
        case TOKEN_INSERT: return "INSERT";
        case TOKEN_CREATE: return "CREATE";
        case TOKEN_DROP: return "DROP";
        case TOKEN_TABLE: return "TABLE";
        case TOKEN_FROM: return "FROM";
        case TOKEN_WHERE: return "WHERE";
        case TOKEN_VALUES: return "VALUES";
        case TOKEN_PRIMARY: return "PRIMARY";
        case TOKEN_KEY: return "KEY";
        case TOKEN_INTO: return "INTO";
        case TOKEN_UPDATE: return "UPDATE";
        case TOKEN_DELETE: return "DELETE";
        case TOKEN_SET: return "SET";
        case TOKEN_AND: return "AND";
        case TOKEN_OR: return "OR";
        case TOKEN_그리고: return "그리고";
        case TOKEN_또는: return "또는";
        case TOKEN_JOIN: return "JOIN";
        case TOKEN_INNER: return "INNER";
        case TOKEN_ON: return "ON";
        case TOKEN_INDEX: return "INDEX";
        case TOKEN_UNIQUE: return "UNIQUE";
        case TOKEN_결합: return "결합";
        case TOKEN_내부결합: return "내부결합";
        case TOKEN_하여: return "하여";
        case TOKEN_와: return "와";
        case TOKEN_과: return "과";

        case TOKEN_조회: return "조회";
        case TOKEN_삽입: return "삽입";
        case TOKEN_생성: return "생성";
        case TOKEN_삭제: return "삭제";
        case TOKEN_수정: return "수정";

        case TOKEN_에서: return "에서";
        case TOKEN_에: return "에";
        case TOKEN_인: return "인";

        case TOKEN_테이블: return "테이블";
        case TOKEN_컬럼: return "컬럼";
        case TOKEN_모든: return "모든";
        case TOKEN_전체: return "전체";
        case TOKEN_모두: return "모두";
        case TOKEN_값: return "값";
        case TOKEN_조건: return "조건";

        case TOKEN_TYPE_INTEGER: return "TYPE_INTEGER";
        case TOKEN_TYPE_TEXT: return "TYPE_TEXT";

        case TOKEN_정수: return "정수";
        case TOKEN_문자열: return "문자열";

        case TOKEN_기본: return "기본";
        case TOKEN_주요: return "주요";
        case TOKEN_키: return "키";
        case TOKEN_인덱스: return "인덱스";
        case TOKEN_유일: return "유일";

        case TOKEN_ASTERISK: return "ASTERISK";
        case TOKEN_COMMA: return "COMMA";
        case TOKEN_SEMICOLON: return "SEMICOLON";
        case TOKEN_LPAREN: return "LPAREN";
        case TOKEN_RPAREN: return "RPAREN";
        case TOKEN_EQUALS: return "EQUALS";
        case TOKEN_GT: return "GT";
        case TOKEN_LT: return "LT";
        case TOKEN_NE: return "NE";
        case TOKEN_GE: return "GE";
        case TOKEN_LE: return "LE";
        case TOKEN_DOT: return "DOT";

        default: return "UNKNOWN";
    }
}
