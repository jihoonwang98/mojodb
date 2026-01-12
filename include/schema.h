#ifndef SCHEMA_H
#define SCHEMA_H

#include "common.h"
#include <stddef.h>
#include <stdbool.h>

/* ============================================================
 * Column Definition
 * ============================================================ */

/**
 * Column definition in a table schema.
 *
 * Each column has:
 * - name: Column name (UTF-8)
 * - type: Data type (INTEGER or TEXT)
 * - is_primary_key: Whether this column is the primary key
 * - offset: Byte offset in the serialized row (calculated by schema_create)
 */
typedef struct {
    char* name;             // Column name (owned, must free)
    DataType type;          // Column data type
    bool is_primary_key;    // Primary key flag
    size_t offset;          // Offset in serialized row
} Column;

/* ============================================================
 * Table Schema
 * ============================================================ */

/**
 * Table schema definition.
 *
 * A schema describes the structure of a table:
 * - table_name: Name of the table
 * - columns: Array of column definitions
 * - column_count: Number of columns
 * - row_size: Total size of a serialized row in bytes
 * - primary_key_index: Index of the primary key column (-1 if none)
 */
typedef struct {
    char* table_name;       // Table name (owned, must free)
    Column* columns;        // Array of columns (owned, must free)
    size_t column_count;    // Number of columns
    size_t row_size;        // Total row size in bytes
    int primary_key_index;  // Index of primary key column (-1 if none)
} TableSchema;

/* ============================================================
 * Schema Management Functions
 * ============================================================ */

/**
 * Create a new table schema.
 *
 * This function:
 * 1. Copies the table name
 * 2. Copies all column definitions
 * 3. Calculates byte offsets for each column
 * 4. Calculates total row size
 * 5. Identifies the primary key column
 *
 * @param table_name Name of the table
 * @param columns Array of column definitions to copy
 * @param column_count Number of columns
 * @return New TableSchema pointer, or NULL on error
 *
 * Row size calculation:
 * - INTEGER: 8 bytes (fixed)
 * - TEXT: 4 bytes (length prefix) + up to 4KB data
 *         We reserve 4KB + 4 bytes = 4100 bytes per TEXT column
 *
 * Note: Caller must eventually call schema_free() to release memory.
 */
TableSchema* schema_create(const char* table_name,
                           const Column* columns,
                           size_t column_count);

/**
 * Find a column by name in the schema.
 *
 * @param schema Table schema to search
 * @param column_name Name of column to find
 * @return Pointer to Column if found, NULL otherwise
 *
 * Note: The returned pointer is owned by the schema; do not free it.
 */
Column* schema_find_column(const TableSchema* schema, const char* column_name);

/**
 * Find the index of a column by name.
 *
 * @param schema Table schema to search
 * @param column_name Name of column to find
 * @return Column index (0-based) if found, -1 otherwise
 */
int schema_find_column_index(const TableSchema* schema, const char* column_name);

/**
 * Get the primary key column.
 *
 * @param schema Table schema
 * @return Pointer to primary key Column if exists, NULL otherwise
 */
Column* schema_get_primary_key(const TableSchema* schema);

/**
 * Free a table schema and all its resources.
 *
 * This function frees:
 * - The table name string
 * - Each column name string
 * - The columns array
 * - The schema struct itself
 *
 * @param schema Schema to free (can be NULL)
 */
void schema_free(TableSchema* schema);

/**
 * Get the name of a data type as a string.
 *
 * @param type Data type
 * @return String representation ("INTEGER", "TEXT", or "UNKNOWN")
 */
const char* data_type_name(DataType type);

/**
 * Get the size of a data type in bytes.
 *
 * @param type Data type
 * @return Size in bytes (8 for INTEGER, 4100 for TEXT)
 */
size_t data_type_size(DataType type);

#endif // SCHEMA_H
