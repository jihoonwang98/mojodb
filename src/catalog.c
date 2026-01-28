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

    // Write index count
    write_u32_le(ptr + offset, (u32)catalog->index_count);
    offset += 4;

    // Write each index
    for (size_t i = 0; i < catalog->index_count; i++) {
        const IndexEntry* entry = &catalog->indexes[i];

        // Write index_name
        u32 index_name_len = (u32)strlen(entry->index_name);
        write_u32_le(ptr + offset, index_name_len);
        offset += 4;
        memcpy(ptr + offset, entry->index_name, index_name_len);
        offset += index_name_len;

        // Write table_name
        u32 table_name_len = (u32)strlen(entry->table_name);
        write_u32_le(ptr + offset, table_name_len);
        offset += 4;
        memcpy(ptr + offset, entry->table_name, table_name_len);
        offset += table_name_len;

        // Write column_name
        u32 column_name_len = (u32)strlen(entry->column_name);
        write_u32_le(ptr + offset, column_name_len);
        offset += 4;
        memcpy(ptr + offset, entry->column_name, column_name_len);
        offset += column_name_len;

        // Write root_page
        write_u32_le(ptr + offset, entry->root_page);
        offset += 4;

        // Write is_unique
        ptr[offset++] = entry->is_unique ? 1 : 0;

        // Write is_primary_key
        ptr[offset++] = entry->is_primary_key ? 1 : 0;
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
    catalog->table_capacity = table_count > 0 ? table_count : INITIAL_CAPACITY;
    catalog->tables = calloc(catalog->table_capacity, sizeof(TableEntry));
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

    // Read index count (check if data exists for backward compatibility)
    if (offset + 4 > PAGE_SIZE) {
        // Old format without indexes - initialize empty
        catalog->index_count = 0;
        catalog->index_capacity = INITIAL_CAPACITY;
        catalog->indexes = calloc(INITIAL_CAPACITY, sizeof(IndexEntry));
        if (!catalog->indexes) {
            return STATUS_ERROR;
        }
        return STATUS_SUCCESS;
    }

    u32 index_count = read_u32_le(ptr + offset);
    offset += 4;

    // Allocate indexes array
    catalog->index_capacity = index_count > 0 ? index_count : INITIAL_CAPACITY;
    catalog->indexes = calloc(catalog->index_capacity, sizeof(IndexEntry));
    if (!catalog->indexes) {
        return STATUS_ERROR;
    }

    // Read each index
    for (u32 i = 0; i < index_count; i++) {
        IndexEntry* entry = &catalog->indexes[i];

        // Read index_name
        u32 index_name_len = read_u32_le(ptr + offset);
        offset += 4;
        entry->index_name = malloc(index_name_len + 1);
        if (!entry->index_name) {
            return STATUS_ERROR;
        }
        memcpy(entry->index_name, ptr + offset, index_name_len);
        entry->index_name[index_name_len] = '\0';
        offset += index_name_len;

        // Read table_name
        u32 table_name_len = read_u32_le(ptr + offset);
        offset += 4;
        entry->table_name = malloc(table_name_len + 1);
        if (!entry->table_name) {
            free(entry->index_name);
            return STATUS_ERROR;
        }
        memcpy(entry->table_name, ptr + offset, table_name_len);
        entry->table_name[table_name_len] = '\0';
        offset += table_name_len;

        // Read column_name
        u32 column_name_len = read_u32_le(ptr + offset);
        offset += 4;
        entry->column_name = malloc(column_name_len + 1);
        if (!entry->column_name) {
            free(entry->index_name);
            free(entry->table_name);
            return STATUS_ERROR;
        }
        memcpy(entry->column_name, ptr + offset, column_name_len);
        entry->column_name[column_name_len] = '\0';
        offset += column_name_len;

        // Read root_page
        entry->root_page = read_u32_le(ptr + offset);
        offset += 4;

        // Read is_unique
        entry->is_unique = (ptr[offset++] != 0);

        // Read is_primary_key
        entry->is_primary_key = (ptr[offset++] != 0);
    }

    catalog->index_count = index_count;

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
    catalog->table_capacity = 0;
    catalog->indexes = NULL;
    catalog->index_count = 0;
    catalog->index_capacity = 0;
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
        catalog->table_capacity = INITIAL_CAPACITY;
        catalog->tables = calloc(catalog->table_capacity, sizeof(TableEntry));
        catalog->index_capacity = INITIAL_CAPACITY;
        catalog->indexes = calloc(catalog->index_capacity, sizeof(IndexEntry));
        if (!catalog->tables || !catalog->indexes) {
            free(catalog->tables);
            free(catalog->indexes);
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
    if (catalog->table_count >= catalog->table_capacity) {
        size_t new_capacity = catalog->table_capacity * 2;
        TableEntry* new_tables = realloc(catalog->tables, new_capacity * sizeof(TableEntry));
        if (!new_tables) {
            return STATUS_ERROR;
        }
        catalog->tables = new_tables;
        catalog->table_capacity = new_capacity;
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

/* ============================================================
 * Index Management Functions
 * ============================================================ */

Status catalog_create_index(Catalog* catalog,
                           const char* index_name,
                           const char* table_name,
                           const char* column_name,
                           bool is_unique,
                           bool is_primary_key) {
    if (!catalog || !index_name || !table_name || !column_name) {
        return STATUS_ERROR;
    }

    // 1. Check for duplicate index name
    if (catalog_find_index(catalog, index_name) != NULL) {
        fprintf(stderr, "Error: Index '%s' already exists\n", index_name);
        return STATUS_ERROR;
    }

    // 2. Validate table exists
    TableEntry* table = catalog_find_table(catalog, table_name);
    if (!table) {
        fprintf(stderr, "Error: Table '%s' does not exist\n", table_name);
        return STATUS_ERROR;
    }

    // 3. Validate column exists in table
    const Column* col = schema_find_column(table->schema, column_name);
    if (!col) {
        fprintf(stderr, "Error: Column '%s' does not exist in table '%s'\n",
                column_name, table_name);
        return STATUS_ERROR;
    }

    // 4. Allocate root page for index B-tree
    page_num_t root_page;
    Status status = pager_allocate_page(catalog->pager, &root_page);
    if (status != STATUS_SUCCESS) {
        fprintf(stderr, "Error: Failed to allocate page for index\n");
        return STATUS_ERROR;
    }

    // Initialize root page as empty index leaf node
    // Note: For now, we use table_leaf structure since index pages
    // are not yet implemented. This will be updated in later phases.
    Page page;
    memset(&page, 0, sizeof(Page));

    // Set page header (use INDEX_LEAF type)
    page.table_leaf.header.page_type = PAGE_TYPE_INDEX_LEAF;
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
        pager_free_page(catalog->pager, root_page);
        return STATUS_ERROR;
    }

    // 5. Expand index array if needed
    if (catalog->index_count >= catalog->index_capacity) {
        size_t new_capacity = catalog->index_capacity * 2;
        IndexEntry* new_indexes = realloc(catalog->indexes,
                                         new_capacity * sizeof(IndexEntry));
        if (!new_indexes) {
            pager_free_page(catalog->pager, root_page);
            return STATUS_ERROR;
        }
        catalog->indexes = new_indexes;
        catalog->index_capacity = new_capacity;
    }

    // 6. Create IndexEntry
    IndexEntry* entry = &catalog->indexes[catalog->index_count];

    entry->index_name = strdup(index_name);
    entry->table_name = strdup(table_name);
    entry->column_name = strdup(column_name);
    entry->root_page = root_page;
    entry->is_unique = is_unique;
    entry->is_primary_key = is_primary_key;

    if (!entry->index_name || !entry->table_name || !entry->column_name) {
        free(entry->index_name);
        free(entry->table_name);
        free(entry->column_name);
        pager_free_page(catalog->pager, root_page);
        return STATUS_ERROR;
    }

    catalog->index_count++;

    // 7. Persist catalog
    return catalog_save(catalog);
}

IndexEntry* catalog_find_index(const Catalog* catalog, const char* index_name) {
    if (!catalog || !index_name) {
        return NULL;
    }

    for (size_t i = 0; i < catalog->index_count; i++) {
        if (strcmp(catalog->indexes[i].index_name, index_name) == 0) {
            return &catalog->indexes[i];
        }
    }

    return NULL;
}

IndexEntry* catalog_find_index_for_column(const Catalog* catalog,
                                          const char* table_name,
                                          const char* column_name) {
    if (!catalog || !table_name || !column_name) {
        return NULL;
    }

    for (size_t i = 0; i < catalog->index_count; i++) {
        IndexEntry* index = &catalog->indexes[i];
        if (strcmp(index->table_name, table_name) == 0 &&
            strcmp(index->column_name, column_name) == 0) {
            return index;
        }
    }

    return NULL;
}

Status catalog_drop_index(Catalog* catalog, const char* index_name) {
    if (!catalog || !index_name) {
        return STATUS_ERROR;
    }

    // Find index
    size_t index_pos = 0;
    bool found = false;
    for (size_t i = 0; i < catalog->index_count; i++) {
        if (strcmp(catalog->indexes[i].index_name, index_name) == 0) {
            index_pos = i;
            found = true;
            break;
        }
    }

    if (!found) {
        fprintf(stderr, "Error: Index '%s' not found\n", index_name);
        return STATUS_ERROR;
    }

    IndexEntry* entry = &catalog->indexes[index_pos];

    // Free index B-tree pages
    pager_free_page(catalog->pager, entry->root_page);

    // Free strings
    free(entry->index_name);
    free(entry->table_name);
    free(entry->column_name);

    // Shift remaining indexes
    if (index_pos < catalog->index_count - 1) {
        memmove(&catalog->indexes[index_pos],
                &catalog->indexes[index_pos + 1],
                (catalog->index_count - index_pos - 1) * sizeof(IndexEntry));
    }

    catalog->index_count--;

    // Persist catalog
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

    // Free all indexes
    if (catalog->indexes) {
        for (size_t i = 0; i < catalog->index_count; i++) {
            free(catalog->indexes[i].index_name);
            free(catalog->indexes[i].table_name);
            free(catalog->indexes[i].column_name);
        }
        free(catalog->indexes);
    }

    free(catalog);
}
