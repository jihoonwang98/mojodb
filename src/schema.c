#define _POSIX_C_SOURCE 200809L
#include "../include/schema.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================
 * Constants
 * ============================================================ */

#define MAX_TEXT_SIZE 4096  // 4KB max text size

/* ============================================================
 * Helper Functions
 * ============================================================ */

const char* data_type_name(DataType type) {
    switch (type) {
        case TYPE_INTEGER:
            return "INTEGER";
        case TYPE_TEXT:
            return "TEXT";
        default:
            return "UNKNOWN";
    }
}

size_t data_type_size(DataType type) {
    switch (type) {
        case TYPE_INTEGER:
            return 8;  // i64 = 8 bytes
        case TYPE_TEXT:
            return 4 + MAX_TEXT_LENGTH;  // 4-byte length prefix + text data
        default:
            return 0;
    }
}

/* ============================================================
 * Schema Management Functions
 * ============================================================ */

TableSchema* schema_create(const char* table_name,
                           const Column* columns,
                           size_t column_count) {
    if (!table_name || !columns || column_count == 0) {
        return NULL;
    }

    // Allocate schema struct
    TableSchema* schema = malloc(sizeof(TableSchema));
    if (!schema) {
        return NULL;
    }

    // Copy table name
    schema->table_name = strdup(table_name);
    if (!schema->table_name) {
        free(schema);
        return NULL;
    }

    // Allocate columns array
    schema->columns = malloc(column_count * sizeof(Column));
    if (!schema->columns) {
        free(schema->table_name);
        free(schema);
        return NULL;
    }

    // Initialize schema fields
    schema->column_count = column_count;
    schema->row_size = 0;
    schema->primary_key_index = -1;

    // Copy columns and calculate offsets
    size_t current_offset = 0;
    for (size_t i = 0; i < column_count; i++) {
        const Column* src_col = &columns[i];
        Column* dest_col = &schema->columns[i];

        // Copy column name
        dest_col->name = strdup(src_col->name);
        if (!dest_col->name) {
            // Cleanup on error
            for (size_t j = 0; j < i; j++) {
                free(schema->columns[j].name);
            }
            free(schema->columns);
            free(schema->table_name);
            free(schema);
            return NULL;
        }

        // Copy column properties
        dest_col->type = src_col->type;
        dest_col->is_primary_key = src_col->is_primary_key;
        dest_col->offset = current_offset;

        // Track primary key
        if (dest_col->is_primary_key) {
            if (schema->primary_key_index != -1) {
                // Multiple primary keys not supported
                fprintf(stderr, "Error: Multiple primary keys not supported\n");
                for (size_t j = 0; j <= i; j++) {
                    free(schema->columns[j].name);
                }
                free(schema->columns);
                free(schema->table_name);
                free(schema);
                return NULL;
            }
            schema->primary_key_index = (int)i;
        }

        // Calculate next offset
        size_t col_size = data_type_size(dest_col->type);
        current_offset += col_size;
    }

    // Set total row size
    schema->row_size = current_offset;

    return schema;
}

Column* schema_find_column(const TableSchema* schema, const char* column_name) {
    if (!schema || !column_name) {
        return NULL;
    }

    for (size_t i = 0; i < schema->column_count; i++) {
        if (strcmp(schema->columns[i].name, column_name) == 0) {
            return &schema->columns[i];
        }
    }

    return NULL;
}

int schema_find_column_index(const TableSchema* schema, const char* column_name) {
    if (!schema || !column_name) {
        return -1;
    }

    for (size_t i = 0; i < schema->column_count; i++) {
        if (strcmp(schema->columns[i].name, column_name) == 0) {
            return (int)i;
        }
    }

    return -1;
}

Column* schema_get_primary_key(const TableSchema* schema) {
    if (!schema || schema->primary_key_index < 0) {
        return NULL;
    }

    return &schema->columns[schema->primary_key_index];
}

void schema_free(TableSchema* schema) {
    if (!schema) {
        return;
    }

    // Free table name
    if (schema->table_name) {
        free(schema->table_name);
    }

    // Free column names
    if (schema->columns) {
        for (size_t i = 0; i < schema->column_count; i++) {
            if (schema->columns[i].name) {
                free(schema->columns[i].name);
            }
        }
        free(schema->columns);
    }

    // Free schema struct
    free(schema);
}
