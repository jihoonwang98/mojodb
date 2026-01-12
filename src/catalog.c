#define _POSIX_C_SOURCE 200809L
#include "../include/catalog.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================
 * Constants
 * ============================================================ */

#define INITIAL_CAPACITY 8

/* ============================================================
 * Helper Functions for Serialization
 * ============================================================ */

static void write_u32_le(u8* buffer, u32 value) {
    buffer[0] = (u8)(value & 0xFF);
    buffer[1] = (u8)((value >> 8) & 0xFF);
    buffer[2] = (u8)((value >> 16) & 0xFF);
    buffer[3] = (u8)((value >> 24) & 0xFF);
}

static u32 read_u32_le(const u8* buffer) {
    u32 value = 0;
    value |= (u32)buffer[0];
    value |= (u32)buffer[1] << 8;
    value |= (u32)buffer[2] << 16;
    value |= (u32)buffer[3] << 24;
    return value;
}

/* ============================================================
 * Catalog Serialization Functions
 * ============================================================ */

/**
 * Serialize catalog to page.
 *
 * Format:
 * - table_count (4 bytes)
 * - For each table:
 *   - root_page (4 bytes)
 *   - table_name_length (4 bytes)
 *   - table_name (variable)
 *   - column_count (4 bytes)
 *   - For each column:
 *     - name_length (4 bytes)
 *     - name (variable)
 *     - type (1 byte)
 *     - is_primary_key (1 byte)
 */
static Status catalog_serialize(const Catalog* catalog, Page* page) {
    u8* ptr = page->raw;
    size_t offset = 0;

    // Write table count
    write_u32_le(ptr + offset, (u32)catalog->table_count);
    offset += 4;

    // Write each table
    for (size_t i = 0; i < catalog->table_count; i++) {
        const TableEntry* entry = &catalog->tables[i];
        const TableSchema* schema = entry->schema;

        // Write root_page
        write_u32_le(ptr + offset, entry->root_page);
        offset += 4;

        // Write table_name
        u32 name_len = (u32)strlen(schema->table_name);
        write_u32_le(ptr + offset, name_len);
        offset += 4;
        memcpy(ptr + offset, schema->table_name, name_len);
        offset += name_len;

        // Write column_count
        write_u32_le(ptr + offset, (u32)schema->column_count);
        offset += 4;

        // Write each column
        for (size_t j = 0; j < schema->column_count; j++) {
            const Column* col = &schema->columns[j];

            // Write column name
            u32 col_name_len = (u32)strlen(col->name);
            write_u32_le(ptr + offset, col_name_len);
            offset += 4;
            memcpy(ptr + offset, col->name, col_name_len);
            offset += col_name_len;

            // Write type
            ptr[offset++] = (u8)col->type;

            // Write is_primary_key
            ptr[offset++] = col->is_primary_key ? 1 : 0;
        }
    }

    if (offset > PAGE_SIZE) {
        fprintf(stderr, "Error: Catalog too large to fit in one page\n");
        return STATUS_ERROR;
    }

    return STATUS_SUCCESS;
}

/**
 * Deserialize catalog from page.
 */
static Status catalog_deserialize(Catalog* catalog, const Page* page) {
    const u8* ptr = page->raw;
    size_t offset = 0;

    // Read table count
    u32 table_count = read_u32_le(ptr + offset);
    offset += 4;

    // Allocate tables array
    catalog->capacity = table_count > 0 ? table_count : INITIAL_CAPACITY;
    catalog->tables = calloc(catalog->capacity, sizeof(TableEntry));
    if (!catalog->tables) {
        return STATUS_ERROR;
    }

    // Read each table
    for (u32 i = 0; i < table_count; i++) {
        // Read root_page
        page_num_t root_page = read_u32_le(ptr + offset);
        offset += 4;

        // Read table_name
        u32 name_len = read_u32_le(ptr + offset);
        offset += 4;
        char* table_name = malloc(name_len + 1);
        if (!table_name) {
            return STATUS_ERROR;
        }
        memcpy(table_name, ptr + offset, name_len);
        table_name[name_len] = '\0';
        offset += name_len;

        // Read column_count
        u32 column_count = read_u32_le(ptr + offset);
        offset += 4;

        // Read columns
        Column* columns = malloc(column_count * sizeof(Column));
        if (!columns) {
            free(table_name);
            return STATUS_ERROR;
        }

        for (u32 j = 0; j < column_count; j++) {
            // Read column name
            u32 col_name_len = read_u32_le(ptr + offset);
            offset += 4;
            char* col_name = malloc(col_name_len + 1);
            if (!col_name) {
                free(table_name);
                free(columns);
                return STATUS_ERROR;
            }
            memcpy(col_name, ptr + offset, col_name_len);
            col_name[col_name_len] = '\0';
            offset += col_name_len;

            // Read type
            DataType type = (DataType)ptr[offset++];

            // Read is_primary_key
            bool is_primary_key = ptr[offset++] != 0;

            // Set column (we'll copy to schema later)
            columns[j].name = col_name;
            columns[j].type = type;
            columns[j].is_primary_key = is_primary_key;
            columns[j].offset = 0;  // Will be calculated by schema_create
        }

        // Create schema
        TableSchema* schema = schema_create(table_name, columns, column_count);
        if (!schema) {
            free(table_name);
            for (u32 k = 0; k < column_count; k++) {
                free(columns[k].name);
            }
            free(columns);
            return STATUS_ERROR;
        }

        // Free temporary arrays (schema_create copied them)
        free(table_name);
        for (u32 k = 0; k < column_count; k++) {
            free(columns[k].name);
        }
        free(columns);

        // Add table entry
        catalog->tables[i].schema = schema;
        catalog->tables[i].root_page = root_page;
        catalog->table_count++;
    }

    return STATUS_SUCCESS;
}

/* ============================================================
 * Catalog Management Functions
 * ============================================================ */

Catalog* catalog_init(Pager* pager) {
    if (!pager) {
        return NULL;
    }

    Catalog* catalog = malloc(sizeof(Catalog));
    if (!catalog) {
        return NULL;
    }

    catalog->tables = NULL;
    catalog->table_count = 0;
    catalog->capacity = 0;
    catalog->pager = pager;

    // Read metadata page to get schema_root
    Page metadata_page;
    Status status = pager_read_page(pager, 0, &metadata_page);
    if (status != STATUS_SUCCESS) {
        free(catalog);
        return NULL;
    }

    page_num_t schema_root = metadata_page.metadata.schema_root;

    // If schema_root is INVALID_PAGE_NUM, this is a new database
    if (schema_root == INVALID_PAGE_NUM) {
        // Initialize empty catalog
        catalog->capacity = INITIAL_CAPACITY;
        catalog->tables = calloc(catalog->capacity, sizeof(TableEntry));
        if (!catalog->tables) {
            free(catalog);
            return NULL;
        }
        return catalog;
    }

    // Load catalog from schema_root page
    Page catalog_page;
    status = pager_read_page(pager, schema_root, &catalog_page);
    if (status != STATUS_SUCCESS) {
        free(catalog);
        return NULL;
    }

    status = catalog_deserialize(catalog, &catalog_page);
    if (status != STATUS_SUCCESS) {
        catalog_free(catalog);
        return NULL;
    }

    return catalog;
}

Status catalog_create_table(Catalog* catalog, TableSchema* schema) {
    if (!catalog || !schema) {
        return STATUS_ERROR;
    }

    // Check for duplicate table name
    if (catalog_find_table(catalog, schema->table_name) != NULL) {
        fprintf(stderr, "Error: Table '%s' already exists\n", schema->table_name);
        return STATUS_ERROR;
    }

    // Allocate root page for table B-tree
    page_num_t root_page;
    Status status = pager_allocate_page(catalog->pager, &root_page);
    if (status != STATUS_SUCCESS) {
        return STATUS_ERROR;
    }

    // Initialize root page as empty leaf node
    Page page;
    memset(&page, 0, sizeof(Page));

    // Set page header
    page.table_leaf.header.page_type = PAGE_TYPE_TABLE_LEAF;
    page.table_leaf.header.flags = 0;
    page.table_leaf.header.cell_count = 0;
    page.table_leaf.header.cell_content_offset = PAGE_SIZE;
    page.table_leaf.header.free_block_offset = 0;

    // Set B-tree node header
    page.table_leaf.btree_header.is_root = 1;
    page.table_leaf.btree_header.reserved = 0;
    page.table_leaf.btree_header.parent = INVALID_PAGE_NUM;

    // Set next_leaf
    page.table_leaf.next_leaf = INVALID_PAGE_NUM;

    status = pager_write_page(catalog->pager, root_page, &page);
    if (status != STATUS_SUCCESS) {
        return STATUS_ERROR;
    }

    // Expand catalog if needed
    if (catalog->table_count >= catalog->capacity) {
        size_t new_capacity = catalog->capacity * 2;
        TableEntry* new_tables = realloc(catalog->tables, new_capacity * sizeof(TableEntry));
        if (!new_tables) {
            return STATUS_ERROR;
        }
        catalog->tables = new_tables;
        catalog->capacity = new_capacity;
    }

    // Add table to catalog
    catalog->tables[catalog->table_count].schema = schema;
    catalog->tables[catalog->table_count].root_page = root_page;
    catalog->table_count++;

    // Save catalog to disk
    return catalog_save(catalog);
}

TableEntry* catalog_find_table(const Catalog* catalog, const char* table_name) {
    if (!catalog || !table_name) {
        return NULL;
    }

    for (size_t i = 0; i < catalog->table_count; i++) {
        if (strcmp(catalog->tables[i].schema->table_name, table_name) == 0) {
            return &catalog->tables[i];
        }
    }

    return NULL;
}

Status catalog_drop_table(Catalog* catalog, const char* table_name) {
    if (!catalog || !table_name) {
        return STATUS_ERROR;
    }

    // Find table index
    int table_index = -1;
    for (size_t i = 0; i < catalog->table_count; i++) {
        if (strcmp(catalog->tables[i].schema->table_name, table_name) == 0) {
            table_index = (int)i;
            break;
        }
    }

    if (table_index < 0) {
        fprintf(stderr, "Error: Table '%s' not found\n", table_name);
        return STATUS_ERROR;
    }

    // Free table's root page (TODO: recursively free entire B-tree)
    page_num_t root_page = catalog->tables[table_index].root_page;
    Status status = pager_free_page(catalog->pager, root_page);
    if (status != STATUS_SUCCESS) {
        fprintf(stderr, "Warning: Failed to free root page %u\n", root_page);
    }

    // Free schema
    schema_free(catalog->tables[table_index].schema);

    // Shift remaining tables
    for (size_t i = table_index; i < catalog->table_count - 1; i++) {
        catalog->tables[i] = catalog->tables[i + 1];
    }
    catalog->table_count--;

    // Save catalog to disk
    return catalog_save(catalog);
}

size_t catalog_get_table_count(const Catalog* catalog) {
    if (!catalog) {
        return 0;
    }
    return catalog->table_count;
}

Status catalog_save(Catalog* catalog) {
    if (!catalog) {
        return STATUS_ERROR;
    }

    // Read metadata page
    Page metadata_page;
    Status status = pager_read_page(catalog->pager, 0, &metadata_page);
    if (status != STATUS_SUCCESS) {
        return STATUS_ERROR;
    }

    page_num_t schema_root = metadata_page.metadata.schema_root;

    // Allocate schema_root page if not exists
    if (schema_root == INVALID_PAGE_NUM) {
        status = pager_allocate_page(catalog->pager, &schema_root);
        if (status != STATUS_SUCCESS) {
            return STATUS_ERROR;
        }

        // Update metadata page
        metadata_page.metadata.schema_root = schema_root;
        status = pager_write_page(catalog->pager, 0, &metadata_page);
        if (status != STATUS_SUCCESS) {
            return STATUS_ERROR;
        }
    }

    // Serialize catalog to page
    Page catalog_page;
    memset(&catalog_page, 0, sizeof(Page));
    status = catalog_serialize(catalog, &catalog_page);
    if (status != STATUS_SUCCESS) {
        return STATUS_ERROR;
    }

    // Write catalog page
    status = pager_write_page(catalog->pager, schema_root, &catalog_page);
    if (status != STATUS_SUCCESS) {
        return STATUS_ERROR;
    }

    return STATUS_SUCCESS;
}

void catalog_free(Catalog* catalog) {
    if (!catalog) {
        return;
    }

    // Free all table schemas
    if (catalog->tables) {
        for (size_t i = 0; i < catalog->table_count; i++) {
            schema_free(catalog->tables[i].schema);
        }
        free(catalog->tables);
    }

    free(catalog);
}
