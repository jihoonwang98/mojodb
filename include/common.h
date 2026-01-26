#ifndef MOJODB_COMMON_H
#define MOJODB_COMMON_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/*
 * MojoDB Common Types and Constants
 *
 * This header defines fundamental types, constants, and enums
 * used throughout the MojoDB project.
 */

/* ============================================================
 * Data Types
 * ============================================================ */

typedef enum {
    TYPE_INTEGER,  /* Signed 64-bit integer */
    TYPE_TEXT      /* Variable-length UTF-8 string (max 4000 bytes) */
} DataType;

/* Maximum length for TEXT values
 * Set to 1000 to support tables with multiple TEXT columns.
 * Cell size calculation (worst case: 1 INTEGER + 3 TEXT columns):
 * - Cell header: 12 bytes (8-byte key + 4-byte payload_size)
 * - Payload: 8 + 3*(4 + 1000) = 8 + 3012 = 3020 bytes
 * - Total cell: 12 + 3020 = 3032 bytes
 * - With cell pointer (2 bytes): 3034 bytes < 4078 bytes (page usable space)
 */
#define MAX_TEXT_LENGTH 1000

/* ============================================================
 * Status Codes
 * ============================================================ */

typedef enum {
    STATUS_SUCCESS = 0,
    STATUS_ERROR,
    STATUS_NOT_FOUND,
    STATUS_DUPLICATE_KEY,
    STATUS_FULL,
    STATUS_INVALID_ARGUMENT,
    STATUS_IO_ERROR,
    STATUS_NO_MEMORY,
    STATUS_CORRUPTION
} Status;

/* ============================================================
 * Type Aliases for Clarity
 * ============================================================ */

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef int8_t   i8;
typedef int16_t  i16;
typedef int32_t  i32;
typedef int64_t  i64;

/* ============================================================
 * Database Constants
 * ============================================================ */

#define MOJODB_MAGIC 0x4D4F4A4F  /* "MOJO" in ASCII */
#define MOJODB_VERSION 1

/* B-tree default order */
#define BTREE_DEFAULT_ORDER 4

/* Buffer pool default size (number of pages) */
#define BUFFER_POOL_DEFAULT_SIZE 100

/* ============================================================
 * UTF-8 Helper Functions
 * ============================================================ */

/**
 * Get the byte length of a UTF-8 character from its first byte.
 *
 * Returns:
 *   1 for ASCII (0xxxxxxx)
 *   2 for 2-byte UTF-8 (110xxxxx)
 *   3 for 3-byte UTF-8 (1110xxxx) - Korean characters
 *   4 for 4-byte UTF-8 (11110xxx)
 *   1 for invalid UTF-8 (fallback)
 */
static inline int utf8_char_size(unsigned char byte) {
    if ((byte & 0x80) == 0x00) return 1;  // 0xxxxxxx (ASCII)
    if ((byte & 0xE0) == 0xC0) return 2;  // 110xxxxx
    if ((byte & 0xF0) == 0xE0) return 3;  // 1110xxxx (한글은 3바이트)
    if ((byte & 0xF8) == 0xF0) return 4;  // 11110xxx
    return 1;  // Invalid UTF-8, treat as single byte
}

/**
 * Check if a UTF-8 character can start an identifier.
 *
 * Rules:
 * - ASCII: A-Z, a-z, _ (underscore)
 * - Non-ASCII: All multibyte UTF-8 characters (한글, 중국어, 일본어 등)
 *
 * Returns: true if the character can start an identifier
 */
static inline bool utf8_is_alpha(const char* str) {
    unsigned char c = (unsigned char)*str;

    // ASCII range: letters or underscore
    if (c < 0x80) {
        return (c >= 'A' && c <= 'Z') ||
               (c >= 'a' && c <= 'z') ||
               (c == '_');
    }

    // Non-ASCII multibyte character: allow all
    // This includes Korean (한글), Chinese, Japanese, etc.
    return (c & 0xC0) == 0xC0;  // 110xxxxx or 1110xxxx or 11110xxx
}

/**
 * Check if a UTF-8 character can be part of an identifier.
 *
 * Rules:
 * - ASCII: A-Z, a-z, 0-9, _ (underscore)
 * - Non-ASCII: All multibyte UTF-8 characters
 *
 * Returns: true if the character can be in an identifier
 */
static inline bool utf8_is_alnum(const char* str) {
    unsigned char c = (unsigned char)*str;

    // ASCII range: letters, digits, or underscore
    if (c < 0x80) {
        return (c >= 'A' && c <= 'Z') ||
               (c >= 'a' && c <= 'z') ||
               (c >= '0' && c <= '9') ||
               (c == '_');
    }

    // Non-ASCII multibyte character: allow all
    return (c & 0xC0) == 0xC0;
}

#endif /* MOJODB_COMMON_H */
