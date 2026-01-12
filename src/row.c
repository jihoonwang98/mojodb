#define _POSIX_C_SOURCE 200809L
#include "../include/row.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================
 * Helper Functions for Serialization
 * ============================================================ */

/**
 * Write a 64-bit integer in little-endian format.
 */
static void write_i64_le(u8* buffer, i64 value) {
    buffer[0] = (u8)(value & 0xFF);
    buffer[1] = (u8)((value >> 8) & 0xFF);
    buffer[2] = (u8)((value >> 16) & 0xFF);
    buffer[3] = (u8)((value >> 24) & 0xFF);
    buffer[4] = (u8)((value >> 32) & 0xFF);
    buffer[5] = (u8)((value >> 40) & 0xFF);
    buffer[6] = (u8)((value >> 48) & 0xFF);
    buffer[7] = (u8)((value >> 56) & 0xFF);
}

/**
 * Read a 64-bit integer in little-endian format.
 */
static i64 read_i64_le(const u8* buffer) {
    i64 value = 0;
    value |= (i64)buffer[0];
    value |= (i64)buffer[1] << 8;
    value |= (i64)buffer[2] << 16;
    value |= (i64)buffer[3] << 24;
    value |= (i64)buffer[4] << 32;
    value |= (i64)buffer[5] << 40;
    value |= (i64)buffer[6] << 48;
    value |= (i64)buffer[7] << 56;
    return value;
}

/**
 * Write a 32-bit unsigned integer in little-endian format.
 */
static void write_u32_le(u8* buffer, u32 value) {
    buffer[0] = (u8)(value & 0xFF);
    buffer[1] = (u8)((value >> 8) & 0xFF);
    buffer[2] = (u8)((value >> 16) & 0xFF);
    buffer[3] = (u8)((value >> 24) & 0xFF);
}

/**
 * Read a 32-bit unsigned integer in little-endian format.
 */
static u32 read_u32_le(const u8* buffer) {
    u32 value = 0;
    value |= (u32)buffer[0];
    value |= (u32)buffer[1] << 8;
    value |= (u32)buffer[2] << 16;
    value |= (u32)buffer[3] << 24;
    return value;
}

/* ============================================================
 * Value Management Functions
 * ============================================================ */

Value* value_create_integer(i64 integer_value) {
    Value* value = malloc(sizeof(Value));
    if (!value) {
        return NULL;
    }

    value->type = TYPE_INTEGER;
    value->data.integer_value = integer_value;

    return value;
}

Value* value_create_text(const char* text_value) {
    if (!text_value) {
        return NULL;
    }

    Value* value = malloc(sizeof(Value));
    if (!value) {
        return NULL;
    }

    value->type = TYPE_TEXT;
    value->data.text_value = strdup(text_value);
    if (!value->data.text_value) {
        free(value);
        return NULL;
    }

    return value;
}

void value_free(Value* value) {
    if (!value) {
        return;
    }

    if (value->type == TYPE_TEXT && value->data.text_value) {
        free(value->data.text_value);
    }

    free(value);
}

/* ============================================================
 * Row Management Functions
 * ============================================================ */

Row* row_create(size_t value_count) {
    if (value_count == 0) {
        return NULL;
    }

    Row* row = malloc(sizeof(Row));
    if (!row) {
        return NULL;
    }

    row->values = calloc(value_count, sizeof(Value));
    if (!row->values) {
        free(row);
        return NULL;
    }

    row->value_count = value_count;

    return row;
}

void row_free(Row* row) {
    if (!row) {
        return;
    }

    if (row->values) {
        for (size_t i = 0; i < row->value_count; i++) {
            if (row->values[i].type == TYPE_TEXT && row->values[i].data.text_value) {
                free(row->values[i].data.text_value);
            }
        }
        free(row->values);
    }

    free(row);
}

/* ============================================================
 * Row Serialization Functions
 * ============================================================ */

Status row_serialize(const Row* row, const TableSchema* schema, u8* buffer) {
    if (!row || !schema || !buffer) {
        return STATUS_ERROR;
    }

    if (row->value_count != schema->column_count) {
        fprintf(stderr, "Error: Row value count (%zu) does not match schema column count (%zu)\n",
                row->value_count, schema->column_count);
        return STATUS_ERROR;
    }

    // Serialize each column
    for (size_t i = 0; i < schema->column_count; i++) {
        const Column* col = &schema->columns[i];
        const Value* val = &row->values[i];
        u8* dest = buffer + col->offset;

        if (val->type != col->type) {
            fprintf(stderr, "Error: Value type mismatch at column %zu\n", i);
            return STATUS_ERROR;
        }

        if (col->type == TYPE_INTEGER) {
            // Serialize INTEGER: 8 bytes little-endian
            write_i64_le(dest, val->data.integer_value);
        } else if (col->type == TYPE_TEXT) {
            // Serialize TEXT: 4-byte length + string bytes
            const char* text = val->data.text_value ? val->data.text_value : "";
            size_t text_len = strlen(text);

            if (text_len > MAX_TEXT_LENGTH) {
                fprintf(stderr, "Error: Text value too long (%zu > %d)\n",
                        text_len, MAX_TEXT_LENGTH);
                return STATUS_ERROR;
            }

            // Write length
            write_u32_le(dest, (u32)text_len);

            // Write string bytes
            if (text_len > 0) {
                memcpy(dest + 4, text, text_len);
            }

            // Zero-fill remaining space
            if (text_len < MAX_TEXT_LENGTH) {
                memset(dest + 4 + text_len, 0, MAX_TEXT_LENGTH - text_len);
            }
        }
    }

    return STATUS_SUCCESS;
}

Row* row_deserialize(const u8* buffer, const TableSchema* schema) {
    if (!buffer || !schema) {
        return NULL;
    }

    Row* row = row_create(schema->column_count);
    if (!row) {
        return NULL;
    }

    // Deserialize each column
    for (size_t i = 0; i < schema->column_count; i++) {
        const Column* col = &schema->columns[i];
        Value* val = &row->values[i];
        const u8* src = buffer + col->offset;

        val->type = col->type;

        if (col->type == TYPE_INTEGER) {
            // Deserialize INTEGER: 8 bytes little-endian
            val->data.integer_value = read_i64_le(src);
        } else if (col->type == TYPE_TEXT) {
            // Deserialize TEXT: 4-byte length + string bytes
            u32 text_len = read_u32_le(src);

            if (text_len > MAX_TEXT_LENGTH) {
                fprintf(stderr, "Error: Deserialized text length too long (%u > %d)\n",
                        text_len, MAX_TEXT_LENGTH);
                row_free(row);
                return NULL;
            }

            // Allocate and copy string
            val->data.text_value = malloc(text_len + 1);
            if (!val->data.text_value) {
                row_free(row);
                return NULL;
            }

            if (text_len > 0) {
                memcpy(val->data.text_value, src + 4, text_len);
            }
            val->data.text_value[text_len] = '\0';
        }
    }

    return row;
}

/* ============================================================
 * Row Access Functions
 * ============================================================ */

Value* row_get_value(const Row* row, size_t column_index) {
    if (!row || column_index >= row->value_count) {
        return NULL;
    }

    return &row->values[column_index];
}

Status row_set_value(Row* row, size_t column_index, Value* value) {
    if (!row || !value || column_index >= row->value_count) {
        return STATUS_ERROR;
    }

    // Free existing value if it's TEXT
    Value* existing = &row->values[column_index];
    if (existing->type == TYPE_TEXT && existing->data.text_value) {
        free(existing->data.text_value);
    }

    // Copy value data (shallow copy, but text pointer ownership is transferred)
    row->values[column_index] = *value;

    // Free the Value struct itself (but not its text_value, which we just copied)
    free(value);

    return STATUS_SUCCESS;
}
