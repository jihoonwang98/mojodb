#ifndef CATALOG_H
#define CATALOG_H

#include "common.h"
#include "schema.h"
#include "pager.h"
#include <stddef.h>

/* ============================================================
 * Table Entry Structure
 * ============================================================ */

/**
 * TableEntry - Represents a table in the catalog
 *
 * Each table has:
 * - schema: Table schema (columns, types, constraints)
 * - root_page: Root page number of the table's B-tree
 */
typedef struct {
    TableSchema* schema;     // Table schema (owned, must free)
    page_num_t root_page;    // Root page number of table B-tree
} TableEntry;

/* ============================================================
 * Index Entry Structure
 * ============================================================ */

/**
 * IndexEntry - Represents an index in the catalog
 *
 * Each index has:
 * - index_name: Unique identifier for the index
 * - table_name: Name of the table this index belongs to
 * - column_name: Name of the column being indexed
 * - root_page: Root page number of the index's B-tree
 * - is_unique: Whether this is a UNIQUE index
 * - is_primary_key: Whether this was auto-created for PRIMARY KEY
 */
typedef struct {
    char* index_name;          // Index name (owned, must free)
    char* table_name;          // Referenced table (owned, must free)
    char* column_name;         // Indexed column (owned, must free)
    page_num_t root_page;      // Root page of index B-tree
    bool is_unique;            // UNIQUE constraint flag
    bool is_primary_key;       // Auto-created for PK flag
} IndexEntry;

/* ============================================================
 * Catalog Structure
 * ============================================================ */

/**
 * Catalog - Database table catalog
 *
 * The catalog stores metadata about all tables in the database:
 * - tables: Array of table entries
 * - table_count: Number of tables
 * - capacity: Allocated capacity for tables array
 * - pager: Pager instance for persistence
 *
 * The catalog is persisted in the database file using special pages.
 */
typedef struct {
    TableEntry* tables;      // Array of table entries (owned, must free)
    size_t table_count;      // Number of tables
    size_t table_capacity;   // Allocated capacity for tables

    IndexEntry* indexes;     // Array of index entries (owned, must free)
    size_t index_count;      // Number of indexes
    size_t index_capacity;   // Allocated capacity for indexes

    Pager* pager;            // Pager instance (not owned)
} Catalog;

/* ============================================================
 * Catalog Management Functions
 * ============================================================ */

/**
 * Initialize catalog from database.
 *
 * Loads table metadata from the database file.
 * If the database is new, creates an empty catalog.
 *
 * @param pager  Pager instance for the database
 * @return       New Catalog pointer, or NULL on error
 */
Catalog* catalog_init(Pager* pager);

/**
 * Create a new table in the catalog.
 *
 * This function:
 * 1. Validates that the table name is unique
 * 2. Allocates a root page for the table's B-tree
 * 3. Adds the table to the catalog
 * 4. Persists the catalog to disk
 *
 * @param catalog  Catalog instance
 * @param schema   Table schema (ownership transferred to catalog)
 * @return         STATUS_SUCCESS on success, STATUS_ERROR on failure
 */
Status catalog_create_table(Catalog* catalog, TableSchema* schema);

/**
 * Find a table by name.
 *
 * @param catalog     Catalog instance
 * @param table_name  Name of table to find
 * @return            Pointer to TableEntry if found, NULL otherwise
 *
 * Note: The returned pointer is owned by the catalog; do not free it.
 */
TableEntry* catalog_find_table(const Catalog* catalog, const char* table_name);

/**
 * Drop a table from the catalog.
 *
 * This function:
 * 1. Finds the table by name
 * 2. Frees the table's B-tree pages
 * 3. Removes the table from the catalog
 * 4. Persists the catalog to disk
 *
 * @param catalog     Catalog instance
 * @param table_name  Name of table to drop
 * @return            STATUS_SUCCESS on success, STATUS_ERROR if not found
 */
Status catalog_drop_table(Catalog* catalog, const char* table_name);

/* ============================================================
 * Index Management Functions
 * ============================================================ */

/**
 * Create a new index in the catalog.
 *
 * This function:
 * 1. Validates that the index name is unique
 * 2. Validates that the table and column exist
 * 3. Allocates a root page for the index B-tree
 * 4. Adds the index to the catalog
 * 5. Persists the catalog to disk
 *
 * @param catalog      Catalog instance
 * @param index_name   Unique name for the index
 * @param table_name   Name of table to index
 * @param column_name  Name of column to index
 * @param is_unique    Whether this is a UNIQUE index
 * @param is_primary_key Whether this is auto-created for PRIMARY KEY
 * @return             STATUS_SUCCESS on success, STATUS_ERROR on failure
 */
Status catalog_create_index(Catalog* catalog,
                           const char* index_name,
                           const char* table_name,
                           const char* column_name,
                           bool is_unique,
                           bool is_primary_key);

/**
 * Find an index by name.
 *
 * @param catalog     Catalog instance
 * @param index_name  Name of index to find
 * @return            Pointer to IndexEntry if found, NULL otherwise
 *
 * Note: The returned pointer is owned by the catalog; do not free it.
 */
IndexEntry* catalog_find_index(const Catalog* catalog, const char* index_name);

/**
 * Find an index for a specific table column.
 *
 * Used by query optimizer to check if an index exists for a column.
 * If multiple indexes exist on the same column, returns the first one.
 *
 * @param catalog     Catalog instance
 * @param table_name  Name of table
 * @param column_name Name of column
 * @return            Pointer to IndexEntry if found, NULL otherwise
 *
 * Note: The returned pointer is owned by the catalog; do not free it.
 */
IndexEntry* catalog_find_index_for_column(const Catalog* catalog,
                                          const char* table_name,
                                          const char* column_name);

/**
 * Drop an index from the catalog.
 *
 * This function:
 * 1. Finds the index by name
 * 2. Frees the index's B-tree pages
 * 3. Removes the index from the catalog
 * 4. Persists the catalog to disk
 *
 * @param catalog     Catalog instance
 * @param index_name  Name of index to drop
 * @return            STATUS_SUCCESS on success, STATUS_ERROR if not found
 */
Status catalog_drop_index(Catalog* catalog, const char* index_name);

/**
 * Get the number of tables in the catalog.
 *
 * @param catalog  Catalog instance
 * @return         Number of tables
 */
size_t catalog_get_table_count(const Catalog* catalog);

/**
 * Save catalog metadata to disk.
 *
 * Serializes all table schemas and root page numbers to the database file.
 *
 * @param catalog  Catalog instance
 * @return         STATUS_SUCCESS on success, STATUS_ERROR on failure
 */
Status catalog_save(Catalog* catalog);

/**
 * Free catalog and all its resources.
 *
 * This function frees:
 * - All table schemas
 * - The tables array
 * - The catalog struct itself
 *
 * Note: Does NOT free the pager (not owned by catalog).
 *
 * @param catalog  Catalog to free (can be NULL)
 */
void catalog_free(Catalog* catalog);

#endif // CATALOG_H
