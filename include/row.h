#ifndef ROW_H
#define ROW_H

#include "common.h"
#include "schema.h"
#include "ast.h"  // For Value struct
#include <stddef.h>

/* Value struct is defined in ast.h */

/* ============================================================
 * Row Structure
 * ============================================================ */

/**
 * Row structure representing a table row.
 *
 * A Row contains:
 * - values: Array of Value structs (one per column)
 * - value_count: Number of values (matches schema column_count)
 */
typedef struct {
    Value* values;       // Array of values (owned, must free)
    size_t value_count;  // Number of values
} Row;

/* Value management functions (value_create_*, value_free) are declared in ast.h */

/* ============================================================
 * Row Management Functions
 * ============================================================ */

/**
 * Create a Row with the specified number of values.
 *
 * All values are initialized to NULL/0.
 *
 * @param value_count Number of values in the row
 * @return New Row pointer, or NULL on error
 */
Row* row_create(size_t value_count);

/**
 * Free a Row and all its values.
 *
 * This function:
 * - Frees all Value structs in the row
 * - Frees the values array
 * - Frees the Row struct itself
 *
 * @param row Row to free (can be NULL)
 */
void row_free(Row* row);

/* ============================================================
 * Row Serialization Functions
 * ============================================================ */

/**
 * Serialize a Row into a byte buffer according to the schema.
 *
 * Serialization format:
 * - INTEGER: 8 bytes (little-endian i64)
 * - TEXT: 4-byte length (little-endian u32) + UTF-8 string bytes
 *
 * The buffer must be pre-allocated with at least schema->row_size bytes.
 *
 * @param row Row to serialize
 * @param schema Table schema defining the column layout
 * @param buffer Destination buffer (must be at least schema->row_size bytes)
 * @return STATUS_SUCCESS on success, STATUS_ERROR on failure
 */
Status row_serialize(const Row* row, const TableSchema* schema, u8* buffer);

/**
 * Deserialize a Row from a byte buffer according to the schema.
 *
 * Creates a new Row with values read from the buffer.
 *
 * @param buffer Source buffer containing serialized row
 * @param schema Table schema defining the column layout
 * @return New Row pointer, or NULL on error
 */
Row* row_deserialize(const u8* buffer, const TableSchema* schema);

/**
 * Get the value at a specific column index.
 *
 * @param row Row to query
 * @param column_index Column index (0-based)
 * @return Pointer to Value if valid index, NULL otherwise
 */
Value* row_get_value(const Row* row, size_t column_index);

/**
 * Set the value at a specific column index.
 *
 * The existing value at that index (if any) is freed first.
 * The new value is *moved* into the row (ownership transferred).
 *
 * @param row Row to modify
 * @param column_index Column index (0-based)
 * @param value Value to set (ownership transferred, do not free afterwards)
 * @return STATUS_SUCCESS on success, STATUS_ERROR on failure
 */
Status row_set_value(Row* row, size_t column_index, Value* value);

#endif // ROW_H
