#ifndef EXECUTOR_H
#define EXECUTOR_H

#include "common.h"
#include "catalog.h"
#include "ast.h"
#include "row.h"
#include "btree.h"
#include <stddef.h>

/* ============================================================
 * Result Set Structure
 * ============================================================ */

/**
 * ResultSet - Query result with rows and metadata
 *
 * Used for SELECT queries that return data.
 * Rows are stored as a 2D array of Value pointers.
 * P5.5: Added capacity for efficient row addition (avoids O(n²) realloc)
 */
typedef struct {
    char** column_names;     // Array of column names (owned, must free)
    size_t column_count;     // Number of columns
    Value*** rows;           // 2D array of values [row][col] (owned, must free)
    size_t row_count;        // Number of rows
    size_t capacity;         // Allocated capacity (for efficient growth)
} ResultSet;

/* ============================================================
 * Execute Result Structure
 * ============================================================ */

/**
 * ExecuteResult - Result of executing a SQL statement
 *
 * Contains:
 * - status: SUCCESS or ERROR
 * - message: Human-readable message (owned, must free)
 * - result_set: Query results for SELECT (owned, must free, NULL for non-SELECT)
 * - rows_affected: Number of rows affected (INSERT, UPDATE, DELETE)
 */
typedef struct {
    Status status;           // Execution status
    char* message;           // Result message (owned, must free)
    ResultSet* result_set;   // Query results for SELECT (owned, must free, NULL otherwise)
    size_t rows_affected;    // Number of rows affected (INSERT/UPDATE/DELETE)
} ExecuteResult;

/* ============================================================
 * Index Plan Structures (P5.4 - Query Optimization)
 * ============================================================ */

/**
 * Index plan type - How to use index for WHERE clause
 */
typedef enum {
    INDEX_PLAN_NONE,         // No index available → Full table scan
    INDEX_PLAN_POINT,        // Point query: col = value (exact match)
    INDEX_PLAN_RANGE,        // Range query: col > value, col < value, etc.
} IndexPlanType;

/**
 * Index execution plan for WHERE clause
 */
typedef struct {
    IndexPlanType type;      // Plan type
    bool use_index;          // True if index will be used
    IndexEntry* index;       // Index to use (NULL if no index)
    BTreeKey point_value;    // Point query value (for INDEX_PLAN_POINT)
    BTreeKey range_min;      // Range query min (for INDEX_PLAN_RANGE)
    BTreeKey range_max;      // Range query max (for INDEX_PLAN_RANGE)
    char* indexed_column;    // Column name that has index
} IndexPlan;

/* ============================================================
 * Executor Structure
 * ============================================================ */

/**
 * Executor - Query execution engine
 *
 * The executor takes AST nodes and executes them against the database.
 * It uses the catalog to find tables and manages transactions.
 */
typedef struct {
    Catalog* catalog;        // Database catalog (not owned)
    Pager* pager;            // Pager instance (not owned)
} Executor;

/* ============================================================
 * Executor Management Functions
 * ============================================================ */

/**
 * Initialize executor with catalog and pager.
 *
 * @param catalog  Database catalog
 * @param pager    Pager instance
 * @return         New Executor pointer, or NULL on error
 */
Executor* executor_init(Catalog* catalog, Pager* pager);

/**
 * Execute an AST node and return result.
 *
 * This function dispatches to the appropriate executor based on AST node type:
 * - CREATE_TABLE_NODE → execute_create_table()
 * - INSERT_NODE → execute_insert()
 * - SELECT_NODE → execute_select()
 * - UPDATE_NODE → execute_update()
 * - DELETE_NODE → execute_delete()
 *
 * @param executor  Executor instance
 * @param ast       AST node to execute
 * @return          ExecuteResult with status and message (caller must free)
 */
ExecuteResult* executor_execute(Executor* executor, ASTNode* ast);

/**
 * Free executor resources.
 *
 * Note: Does NOT free catalog or pager (not owned by executor).
 *
 * @param executor  Executor to free (can be NULL)
 */
void executor_free(Executor* executor);

/* ============================================================
 * Result Management Functions
 * ============================================================ */

/**
 * Create a new ExecuteResult.
 *
 * @param status         Execution status
 * @param message        Result message (will be copied)
 * @param result_set     ResultSet pointer (ownership transferred, NULL for non-SELECT)
 * @param rows_affected  Number of rows affected
 * @return               New ExecuteResult pointer (caller must free)
 */
ExecuteResult* execute_result_create(Status status, const char* message,
                                      ResultSet* result_set, size_t rows_affected);

/**
 * Free ExecuteResult and all its resources.
 *
 * @param result  ExecuteResult to free (can be NULL)
 */
void execute_result_free(ExecuteResult* result);

/**
 * Create a new ResultSet.
 *
 * @param column_names  Array of column names (will be copied)
 * @param column_count  Number of columns
 * @return              New ResultSet pointer (caller must free)
 */
ResultSet* result_set_create(const char** column_names, size_t column_count);

/**
 * Add a row to ResultSet.
 *
 * @param result_set  ResultSet instance
 * @param row         Array of Values (will be copied)
 * @return            STATUS_SUCCESS or STATUS_ERROR
 */
Status result_set_add_row(ResultSet* result_set, const Value* row);

/**
 * Free ResultSet and all its resources.
 *
 * @param result_set  ResultSet to free (can be NULL)
 */
void result_set_free(ResultSet* result_set);

/* ============================================================
 * Statement-Specific Executors (Forward Declarations)
 * ============================================================ */

/**
 * Execute CREATE TABLE statement.
 *
 * @param executor  Executor instance
 * @param node      CreateTableNode AST
 * @return          ExecuteResult (caller must free)
 */
ExecuteResult* execute_create_table(Executor* executor, CreateTableNode* node);

/**
 * Execute CREATE INDEX statement (P5.2).
 *
 * @param executor  Executor instance
 * @param node      CreateIndexNode AST
 * @return          ExecuteResult (caller must free)
 */
ExecuteResult* execute_create_index(Executor* executor, CreateIndexNode* node);

/**
 * Execute DROP INDEX statement (P5.2).
 *
 * @param executor  Executor instance
 * @param node      DropIndexNode AST
 * @return          ExecuteResult (caller must free)
 */
ExecuteResult* execute_drop_index(Executor* executor, DropIndexNode* node);

/**
 * Execute INSERT statement.
 *
 * @param executor  Executor instance
 * @param node      InsertNode AST
 * @return          ExecuteResult (caller must free)
 */
ExecuteResult* execute_insert(Executor* executor, InsertNode* node);

/**
 * Execute SELECT statement.
 *
 * @param executor  Executor instance
 * @param node      SelectNode AST
 * @return          ExecuteResult (caller must free)
 */
ExecuteResult* execute_select(Executor* executor, SelectNode* node);

/**
 * Execute UPDATE statement.
 *
 * @param executor  Executor instance
 * @param node      UpdateNode AST
 * @return          ExecuteResult (caller must free)
 */
ExecuteResult* execute_update(Executor* executor, UpdateNode* node);

/**
 * Execute DELETE statement.
 *
 * @param executor  Executor instance
 * @param node      DeleteNode AST
 * @return          ExecuteResult (caller must free)
 */
ExecuteResult* execute_delete(Executor* executor, DeleteNode* node);

#endif // EXECUTOR_H
