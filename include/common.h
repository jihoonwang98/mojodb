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
    TYPE_TEXT      /* Variable-length UTF-8 string (max 4KB) */
} DataType;

/* Maximum length for TEXT values (4KB) */
#define MAX_TEXT_LENGTH 4096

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

#endif /* MOJODB_COMMON_H */
