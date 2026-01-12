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
    size_t capacity;         // Allocated capacity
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
