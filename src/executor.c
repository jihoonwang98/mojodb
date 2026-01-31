#define _POSIX_C_SOURCE 200809L
#include "../include/executor.h"
#include "../include/btree.h"
#include "../include/buffer_pool.h"
#include "../include/where_evaluator.h"
#include "../include/join_executor.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================
 * Executor Management Functions
 * ============================================================ */

Executor* executor_init(Catalog* catalog, Pager* pager) {
    if (!catalog || !pager) {
        return NULL;
    }

    Executor* executor = malloc(sizeof(Executor));
    if (!executor) {
        return NULL;
    }

    executor->catalog = catalog;
    executor->pager = pager;

    return executor;
}

ExecuteResult* executor_execute(Executor* executor, ASTNode* ast) {
    if (!executor) {
        return execute_result_create(STATUS_ERROR, "Executor is NULL", NULL, 0);
    }

    if (!ast) {
        return execute_result_create(STATUS_ERROR, "AST is NULL", NULL, 0);
    }

    // Dispatch to appropriate executor based on AST node type
    switch (ast->type) {
        case AST_CREATE_TABLE:
            return execute_create_table(executor, (CreateTableNode*)ast);

        case AST_CREATE_INDEX:
            return execute_create_index(executor, (CreateIndexNode*)ast);

        case AST_DROP_INDEX:
            return execute_drop_index(executor, (DropIndexNode*)ast);

        case AST_INSERT:
            return execute_insert(executor, (InsertNode*)ast);

        case AST_SELECT:
            return execute_select(executor, (SelectNode*)ast);

        case AST_UPDATE:
            return execute_update(executor, (UpdateNode*)ast);

        case AST_DELETE:
            return execute_delete(executor, (DeleteNode*)ast);

        default:
            return execute_result_create(STATUS_ERROR, "Unknown AST node type", NULL, 0);
    }
}

void executor_free(Executor* executor) {
    if (!executor) {
        return;
    }

    // Note: catalog and pager are not owned by executor
    free(executor);
}

/* ============================================================
 * Result Management Functions
 * ============================================================ */

ExecuteResult* execute_result_create(Status status, const char* message,
                                      ResultSet* result_set, size_t rows_affected) {
    ExecuteResult* result = malloc(sizeof(ExecuteResult));
    if (!result) {
        // If allocation fails, clean up result_set
        if (result_set) {
            result_set_free(result_set);
        }
        return NULL;
    }

    result->status = status;
    result->message = message ? strdup(message) : NULL;
    result->result_set = result_set;  // Ownership transferred
    result->rows_affected = rows_affected;

    return result;
}

void execute_result_free(ExecuteResult* result) {
    if (!result) {
        return;
    }

    free(result->message);
    result_set_free(result->result_set);
    free(result);
}

ResultSet* result_set_create(const char** column_names, size_t column_count) {
    if (!column_names || column_count == 0) {
        return NULL;
    }

    ResultSet* rs = malloc(sizeof(ResultSet));
    if (!rs) {
        return NULL;
    }

    // Copy column names
    rs->column_names = malloc(column_count * sizeof(char*));
    if (!rs->column_names) {
        free(rs);
        return NULL;
    }

    for (size_t i = 0; i < column_count; i++) {
        rs->column_names[i] = strdup(column_names[i]);
        if (!rs->column_names[i]) {
            // Cleanup on failure
            for (size_t j = 0; j < i; j++) {
                free(rs->column_names[j]);
            }
            free(rs->column_names);
            free(rs);
            return NULL;
        }
    }

    rs->column_count = column_count;
    rs->rows = NULL;
    rs->row_count = 0;

    return rs;
}

Status result_set_add_row(ResultSet* result_set, const Value* row) {
    if (!result_set || !row) {
        return STATUS_ERROR;
    }

    // Reallocate rows array
    Value*** new_rows = realloc(result_set->rows,
                                (result_set->row_count + 1) * sizeof(Value**));
    if (!new_rows) {
        return STATUS_ERROR;
    }
    result_set->rows = new_rows;

    // Allocate new row
    Value** new_row = malloc(result_set->column_count * sizeof(Value*));
    if (!new_row) {
        return STATUS_ERROR;
    }

    // Copy values
    for (size_t i = 0; i < result_set->column_count; i++) {
        new_row[i] = malloc(sizeof(Value));
        if (!new_row[i]) {
            // Cleanup on failure
            for (size_t j = 0; j < i; j++) {
                if (new_row[j]->type == TYPE_TEXT && new_row[j]->data.text_value) {
                    free(new_row[j]->data.text_value);
                }
                free(new_row[j]);
            }
            free(new_row);
            return STATUS_ERROR;
        }

        new_row[i]->type = row[i].type;
        if (row[i].type == TYPE_INTEGER) {
            new_row[i]->data.integer_value = row[i].data.integer_value;
        } else if (row[i].type == TYPE_TEXT) {
            new_row[i]->data.text_value = row[i].data.text_value ?
                                          strdup(row[i].data.text_value) : NULL;
        }
    }

    result_set->rows[result_set->row_count] = new_row;
    result_set->row_count++;

    return STATUS_SUCCESS;
}

void result_set_free(ResultSet* result_set) {
    if (!result_set) {
        return;
    }

    // Free column names
    if (result_set->column_names) {
        for (size_t i = 0; i < result_set->column_count; i++) {
            free(result_set->column_names[i]);
        }
        free(result_set->column_names);
    }

    // Free rows
    if (result_set->rows) {
        for (size_t i = 0; i < result_set->row_count; i++) {
            if (result_set->rows[i]) {
                for (size_t j = 0; j < result_set->column_count; j++) {
                    if (result_set->rows[i][j]) {
                        if (result_set->rows[i][j]->type == TYPE_TEXT &&
                            result_set->rows[i][j]->data.text_value) {
                            free(result_set->rows[i][j]->data.text_value);
                        }
                        free(result_set->rows[i][j]);
                    }
                }
                free(result_set->rows[i]);
            }
        }
        free(result_set->rows);
    }

    free(result_set);
}

/* ============================================================
 * Statement-Specific Executors (Stubs)
 * ============================================================ */

ExecuteResult* execute_create_table(Executor* executor, CreateTableNode* node) {
    if (!executor || !node) {
        return execute_result_create(STATUS_ERROR, "Invalid parameters", NULL, 0);
    }

    // Convert CreateTableNode to TableSchema
    // Build Column array from ColumnDef array
    Column* columns = malloc(node->column_count * sizeof(Column));
    if (!columns) {
        return execute_result_create(STATUS_ERROR, "Memory allocation failed", NULL, 0);
    }

    for (size_t i = 0; i < node->column_count; i++) {
        columns[i].name = node->columns[i].column_name;  // Note: pointer copy, will be copied by schema_create
        columns[i].type = node->columns[i].type;
        columns[i].is_primary_key = node->columns[i].is_primary_key;
        columns[i].offset = 0;  // Will be calculated by schema_create
    }

    // Create schema
    TableSchema* schema = schema_create(node->table_name, columns, node->column_count);
    free(columns);  // schema_create made its own copy

    if (!schema) {
        return execute_result_create(STATUS_ERROR, "Failed to create schema", NULL, 0);
    }

    // Add table to catalog
    Status status = catalog_create_table(executor->catalog, schema);
    if (status != STATUS_SUCCESS) {
        schema_free(schema);  // catalog_create_table doesn't take ownership on failure
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg), "Failed to create table '%s' (table may already exist)", node->table_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    // Success
    char success_msg[256];
    snprintf(success_msg, sizeof(success_msg), "Table '%s' created successfully", node->table_name);
    return execute_result_create(STATUS_SUCCESS, success_msg, NULL, 0);
}

/* ============================================================
 * Index Building Helper (P5.3)
 * ============================================================ */

/**
 * Build index from existing table data
 *
 * Scans all rows in the table and populates the index with
 * (column_value → primary_key) mappings.
 *
 * @param executor     Executor instance
 * @param index        Index entry to populate
 * @param table        Table to scan
 * @param column_index Column index to extract values from
 * @return             STATUS_SUCCESS or error code
 */
static Status build_index_from_table(Executor* executor,
                                    IndexEntry* index,
                                    TableEntry* table,
                                    int column_index) {
    if (!executor || !index || !table) {
        return STATUS_ERROR;
    }

    /* Open index B-tree */
    BTree* index_btree = NULL;
    Status status = btree_open(executor->pager, index->root_page, &index_btree);
    if (status != STATUS_SUCCESS || !index_btree) {
        return STATUS_ERROR;
    }

    /* Open table B-tree */
    BTree* table_btree = NULL;
    status = btree_open(executor->pager, table->root_page, &table_btree);
    if (status != STATUS_SUCCESS || !table_btree) {
        btree_close(index_btree);
        return STATUS_ERROR;
    }

    /* Create cursor at start of table */
    Cursor* cursor = NULL;
    status = cursor_create(table_btree, &cursor);
    if (status != STATUS_SUCCESS || !cursor) {
        btree_close(table_btree);
        btree_close(index_btree);
        return STATUS_ERROR;
    }

    /* Scan all rows in table */
    while (!cursor_at_end(cursor)) {
        /* Get row primary key (from cursor key) */
        BTreeKey primary_key;
        status = cursor_get_key(cursor, &primary_key);
        if (status != STATUS_SUCCESS) {
            cursor_close(cursor);
            btree_close(table_btree);
            btree_close(index_btree);
            return status;
        }

        /* Get row payload */
        u8* row_payload = NULL;
        u32 payload_size = 0;
        status = cursor_get_value(cursor, &row_payload, &payload_size);
        if (status != STATUS_SUCCESS) {
            cursor_close(cursor);
            btree_close(table_btree);
            btree_close(index_btree);
            return status;
        }

        /* Deserialize row */
        Row* row = row_deserialize(row_payload, table->schema);
        free(row_payload);

        if (!row) {
            cursor_advance(cursor);
            continue;
        }

        /* Extract column value at column_index */
        BTreeKey column_value = 0;

        /* Only support INTEGER columns for P5.3 */
        if (column_index >= 0 && column_index < (int)table->schema->column_count) {
            if (table->schema->columns[column_index].type == TYPE_INTEGER) {
                Value* value = row_get_value(row, column_index);
                if (value && value->type == TYPE_INTEGER) {
                    column_value = value->data.integer_value;

                    /* Insert (column_value → primary_key) into index */
                    status = btree_insert_index(index_btree, column_value, primary_key);

                    if (status != STATUS_SUCCESS) {
                        row_free(row);
                        cursor_close(cursor);
                        btree_close(table_btree);
                        btree_close(index_btree);
                        return status;
                    }
                }
            }
        }

        row_free(row);

        /* Advance to next row */
        status = cursor_advance(cursor);
        if (status != STATUS_SUCCESS) {
            /* Reached end of table */
            break;
        }
    }

    /* Cleanup */
    cursor_close(cursor);
    btree_close(table_btree);
    btree_close(index_btree);

    return STATUS_SUCCESS;
}

/* ============================================================
 * CREATE INDEX Executor (P5.2)
 * ============================================================ */

ExecuteResult* execute_create_index(Executor* executor, CreateIndexNode* node) {
    if (!executor || !node) {
        return execute_result_create(STATUS_ERROR, "Invalid parameters", NULL, 0);
    }

    // 1. Validate table exists
    TableEntry* table = catalog_find_table(executor->catalog, node->table_name);
    if (!table) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg),
                "Table '%s' does not exist", node->table_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    // 2. Validate column exists in table
    int column_index = schema_find_column_index(table->schema, node->column_name);
    if (column_index < 0) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg),
                "Column '%s' does not exist in table '%s'",
                node->column_name, node->table_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    // 3. Check for duplicate index name
    if (catalog_find_index(executor->catalog, node->index_name) != NULL) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg),
                "Index '%s' already exists", node->index_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    // 4. Create index in catalog
    // NOTE: catalog_create_index already allocates root page and initializes it
    Status status = catalog_create_index(executor->catalog,
                                        node->index_name,
                                        node->table_name,
                                        node->column_name,
                                        node->is_unique,
                                        false);  // is_primary_key = false

    if (status != STATUS_SUCCESS) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg),
                "Failed to create index '%s'", node->index_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    // 5. Build index from existing table data
    // Find the newly created index
    IndexEntry* index = catalog_find_index(executor->catalog, node->index_name);
    if (!index) {
        return execute_result_create(STATUS_ERROR,
                                    "Internal error: index not found after creation",
                                    NULL, 0);
    }

    // P5.3: Build index from existing table data
    status = build_index_from_table(executor, index, table, column_index);
    if (status != STATUS_SUCCESS) {
        catalog_drop_index(executor->catalog, node->index_name);
        return execute_result_create(STATUS_ERROR, "Failed to build index", NULL, 0);
    }

    char success_msg[256];
    snprintf(success_msg, sizeof(success_msg),
            "Index '%s' created on %s.%s",
            node->index_name, node->table_name, node->column_name);
    return execute_result_create(STATUS_SUCCESS, success_msg, NULL, 0);
}

/* ============================================================
 * DROP INDEX Executor (P5.2)
 * ============================================================ */

ExecuteResult* execute_drop_index(Executor* executor, DropIndexNode* node) {
    if (!executor || !node) {
        return execute_result_create(STATUS_ERROR, "Invalid parameters", NULL, 0);
    }

    // 1. Validate index exists
    IndexEntry* index = catalog_find_index(executor->catalog, node->index_name);
    if (!index) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg),
                "Index '%s' does not exist", node->index_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    // 2. Drop index from catalog (this also frees the B-tree pages)
    Status status = catalog_drop_index(executor->catalog, node->index_name);

    if (status != STATUS_SUCCESS) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg),
                "Failed to drop index '%s'", node->index_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    char success_msg[256];
    snprintf(success_msg, sizeof(success_msg),
            "Index '%s' dropped successfully", node->index_name);
    return execute_result_create(STATUS_SUCCESS, success_msg, NULL, 0);
}

ExecuteResult* execute_insert(Executor* executor, InsertNode* node) {
    if (!executor || !node) {
        return execute_result_create(STATUS_ERROR, "Invalid parameters", NULL, 0);
    }

    // Find table in catalog
    TableEntry* entry = catalog_find_table(executor->catalog, node->table_name);
    if (!entry) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg), "Table '%s' does not exist", node->table_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    TableSchema* schema = entry->schema;

    // Validate value count matches column count
    if (node->value_count != schema->column_count) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg),
                 "Column count mismatch: expected %zu, got %zu",
                 schema->column_count, node->value_count);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    // Create Row from InsertNode values
    Row* row = row_create(schema->column_count);
    if (!row) {
        return execute_result_create(STATUS_ERROR, "Failed to create row", NULL, 0);
    }

    // Copy values into row
    for (size_t i = 0; i < node->value_count; i++) {
        Value* src_val = node->values[i];

        // Type check
        if (src_val->type != schema->columns[i].type) {
            row_free(row);
            char error_msg[256];
            snprintf(error_msg, sizeof(error_msg),
                     "Type mismatch for column '%s': expected %d, got %d",
                     schema->columns[i].name, schema->columns[i].type, src_val->type);
            return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
        }

        // Copy value
        row->values[i].type = src_val->type;
        if (src_val->type == TYPE_INTEGER) {
            row->values[i].data.integer_value = src_val->data.integer_value;
        } else if (src_val->type == TYPE_TEXT) {
            row->values[i].data.text_value = src_val->data.text_value ?
                                              strdup(src_val->data.text_value) : NULL;
        }
    }

    // Get PRIMARY KEY value
    if (schema->primary_key_index < 0) {
        row_free(row);
        return execute_result_create(STATUS_ERROR, "Table has no PRIMARY KEY", NULL, 0);
    }

    Value* pk_value = &row->values[schema->primary_key_index];
    if (pk_value->type != TYPE_INTEGER) {
        row_free(row);
        return execute_result_create(STATUS_ERROR, "PRIMARY KEY must be INTEGER", NULL, 0);
    }

    BTreeKey key = pk_value->data.integer_value;

    // Serialize row to buffer
    u8* buffer = malloc(schema->row_size);
    if (!buffer) {
        row_free(row);
        return execute_result_create(STATUS_ERROR, "Memory allocation failed", NULL, 0);
    }

    Status serialize_status = row_serialize(row, schema, buffer);
    if (serialize_status != STATUS_SUCCESS) {
        free(buffer);
        row_free(row);
        return execute_result_create(STATUS_ERROR, "Row serialization failed", NULL, 0);
    }

    // Insert into B-tree with actual row data
    BTree btree;
    btree.pager = executor->pager;
    btree.root_page_num = entry->root_page;

    Status status = btree_insert(&btree, key, buffer, schema->row_size);

    // Update catalog's root page in case of split
    entry->root_page = btree.root_page_num;

    // Cleanup
    free(buffer);
    row_free(row);

    if (status == STATUS_DUPLICATE_KEY) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg),
                 "PRIMARY KEY constraint violated: key %lld already exists", (long long)key);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    if (status != STATUS_SUCCESS) {
        return execute_result_create(STATUS_ERROR, "Failed to insert into B-tree", NULL, 0);
    }

    // Success
    char success_msg[256];
    snprintf(success_msg, sizeof(success_msg),
             "1 row inserted into table '%s'", node->table_name);
    return execute_result_create(STATUS_SUCCESS, success_msg, NULL, 1);
}

/* Forward declaration for JOIN execution */
static ExecuteResult* execute_select_with_join(Executor* executor, SelectNode* node);

ExecuteResult* execute_select(Executor* executor, SelectNode* node) {
    if (!executor || !node) {
        return execute_result_create(STATUS_ERROR, "Invalid parameters", NULL, 0);
    }

    // Check for JOIN clause
    if (node->join_clause) {
        return execute_select_with_join(executor, node);
    }

    // Find table in catalog
    TableEntry* entry = catalog_find_table(executor->catalog, node->table_name);
    if (!entry) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg), "Table '%s' does not exist", node->table_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    TableSchema* schema = entry->schema;

    // Determine which columns to select
    const char** result_columns = NULL;
    size_t result_column_count = 0;

    if (node->column_count == 0) {
        // SELECT * - all columns
        result_column_count = schema->column_count;
        result_columns = malloc(result_column_count * sizeof(char*));
        if (!result_columns) {
            return execute_result_create(STATUS_ERROR, "Memory allocation failed", NULL, 0);
        }
        for (size_t i = 0; i < result_column_count; i++) {
            result_columns[i] = schema->columns[i].name;
        }
    } else {
        // SELECT specific columns - validate they exist
        result_column_count = node->column_count;
        result_columns = malloc(result_column_count * sizeof(char*));
        if (!result_columns) {
            return execute_result_create(STATUS_ERROR, "Memory allocation failed", NULL, 0);
        }
        for (size_t i = 0; i < node->column_count; i++) {
            Column* col = schema_find_column(schema, node->columns[i]);
            if (!col) {
                free(result_columns);
                char error_msg[256];
                snprintf(error_msg, sizeof(error_msg),
                         "Column '%s' does not exist in table '%s'",
                         node->columns[i], node->table_name);
                return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
            }
            result_columns[i] = node->columns[i];
        }
    }

    // Create result set
    ResultSet* rs = result_set_create(result_columns, result_column_count);
    free(result_columns);

    if (!rs) {
        return execute_result_create(STATUS_ERROR, "Failed to create result set", NULL, 0);
    }

    // Scan B-tree and deserialize rows
    BTree btree;
    btree.pager = executor->pager;
    btree.root_page_num = entry->root_page;

    Cursor* cursor = NULL;
    Status cursor_status = cursor_create(&btree, &cursor);
    if (cursor_status == STATUS_SUCCESS) {
        while (!cursor_at_end(cursor)) {
            // Get payload from current cell
            u8* payload = NULL;
            u32 payload_size = 0;

            Status value_status = cursor_get_value(cursor, &payload, &payload_size);
            if (value_status == STATUS_SUCCESS) {
                // Deserialize row from payload
                Row* row = row_deserialize(payload, schema);
                free(payload);  // Must free payload!

                if (row) {
                    // Evaluate WHERE clause
                    bool matches = where_evaluate(node->where, row, schema);

                    if (matches) {
                        // Add row values to result set
                        // Note: result_set_add_row copies the values
                        if (node->column_count == 0) {
                            // SELECT * - add all columns
                            result_set_add_row(rs, row->values);
                        } else {
                            // SELECT specific columns - filter values
                            Value* filtered_values = malloc(result_column_count * sizeof(Value));
                            if (filtered_values) {
                                for (size_t i = 0; i < result_column_count; i++) {
                                    int col_index = schema_find_column_index(schema, node->columns[i]);
                                    if (col_index >= 0) {
                                        filtered_values[i] = row->values[col_index];
                                    }
                                }
                                result_set_add_row(rs, filtered_values);
                                free(filtered_values);
                            }
                        }
                    }
                    row_free(row);
                }
            }

            cursor_advance(cursor);
        }
        cursor_close(cursor);
    }

    // Success message
    char success_msg[256];
    snprintf(success_msg, sizeof(success_msg),
             "%zu row(s) selected from table '%s'", rs->row_count, node->table_name);

    return execute_result_create(STATUS_SUCCESS, success_msg, rs, rs->row_count);
}

/**
 * Execute SELECT with JOIN clause
 *
 * P4.5: Supports single INNER JOIN with ON condition (stub evaluation)
 * P4.7: Supports column projection for JOIN results
 * P4.8: Will support multiple JOINs and complex conditions
 */
static ExecuteResult* execute_select_with_join(Executor* executor, SelectNode* node) {
    if (!executor || !node || !node->join_clause) {
        return execute_result_create(STATUS_ERROR, "Invalid JOIN parameters", NULL, 0);
    }

    // Find left table
    TableEntry* left_table = catalog_find_table(executor->catalog, node->table_name);
    if (!left_table) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg), "Left table '%s' does not exist", node->table_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    // Find right table (first JOIN only for P4.5)
    TableEntry* right_table = catalog_find_table(executor->catalog, node->join_clause->table_name);
    if (!right_table) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg), "Right table '%s' does not exist",
                node->join_clause->table_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    // Create JOIN context
    JoinContext ctx = {
        .left_table = left_table,
        .right_table = right_table,
        .on_condition = node->join_clause->on_condition,
        .catalog = executor->catalog,
        .pager = executor->pager
    };

    // Execute nested loop join (returns full result with all columns)
    ResultSet* full_result = execute_nested_loop_join(&ctx);

    if (!full_result) {
        return execute_result_create(STATUS_ERROR, "JOIN execution failed", NULL, 0);
    }

    // P4.8: Apply WHERE filtering BEFORE projection
    ResultSet* filtered_result = filter_join_result_where(
        full_result,
        node->where,         // WHERE clause (NULL = no filtering)
        left_table->schema,
        right_table->schema
    );

    // Free full result (no longer needed)
    result_set_free(full_result);

    if (!filtered_result) {
        // WHERE filtering error
        return execute_result_create(STATUS_ERROR, "WHERE filtering failed", NULL, 0);
    }

    // P4.7: Apply column projection
    ResultSet* projected_result = apply_column_projection(
        filtered_result,
        node->columns,       // Requested columns (NULL = SELECT *)
        node->column_count,  // Number of columns (0 = SELECT *)
        left_table->schema,
        right_table->schema
    );

    // Free filtered result (no longer needed)
    result_set_free(filtered_result);

    if (!projected_result) {
        // Column resolution error
        return execute_result_create(STATUS_ERROR, "Column not found in JOIN result", NULL, 0);
    }

    // Success message
    char success_msg[256];
    snprintf(success_msg, sizeof(success_msg),
             "%zu row(s) selected from JOIN", projected_result->row_count);

    return execute_result_create(STATUS_SUCCESS, success_msg, projected_result, projected_result->row_count);
}

ExecuteResult* execute_update(Executor* executor, UpdateNode* node) {
    if (!executor || !node) {
        return execute_result_create(STATUS_ERROR, "Invalid parameters", NULL, 0);
    }

    // Find table in catalog
    TableEntry* entry = catalog_find_table(executor->catalog, node->table_name);
    if (!entry) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg), "Table '%s' does not exist", node->table_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    TableSchema* schema = entry->schema;

    // Find column to update
    Column* update_col = schema_find_column(schema, node->column_name);
    if (!update_col) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg),
                 "Column '%s' does not exist in table '%s'",
                 node->column_name, node->table_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    int update_col_index = schema_find_column_index(schema, node->column_name);

    // Type check
    if (node->new_value->type != update_col->type) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg),
                 "Type mismatch for column '%s': expected %d, got %d",
                 node->column_name, update_col->type, node->new_value->type);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    // Cannot update PRIMARY KEY
    if (update_col_index == schema->primary_key_index) {
        return execute_result_create(STATUS_ERROR,
                                      "Cannot update PRIMARY KEY column", NULL, 0);
    }

    // Scan B-tree and collect keys to update
    BTree btree;
    btree.pager = executor->pager;
    btree.root_page_num = entry->root_page;

    // Collect keys to update (avoid modifying during iteration)
    BTreeKey* keys_to_update = NULL;
    size_t keys_capacity = 16;
    size_t keys_count = 0;
    keys_to_update = malloc(keys_capacity * sizeof(BTreeKey));
    if (!keys_to_update) {
        return execute_result_create(STATUS_ERROR, "Memory allocation failed", NULL, 0);
    }

    Cursor* cursor = NULL;
    Status cursor_status = cursor_create(&btree, &cursor);
    if (cursor_status == STATUS_SUCCESS) {
        while (!cursor_at_end(cursor)) {
            // Get payload from current cell
            u8* payload = NULL;
            u32 payload_size = 0;

            Status value_status = cursor_get_value(cursor, &payload, &payload_size);
            if (value_status == STATUS_SUCCESS) {
                // Deserialize row
                Row* row = row_deserialize(payload, schema);
                free(payload);

                if (row) {
                    // Evaluate WHERE clause
                    bool should_update = where_evaluate(node->where, row, schema);

                    if (should_update) {
                        // Add key to update list
                        if (keys_count >= keys_capacity) {
                            keys_capacity *= 2;
                            BTreeKey* new_keys = realloc(keys_to_update, keys_capacity * sizeof(BTreeKey));
                            if (!new_keys) {
                                free(keys_to_update);
                                row_free(row);
                                cursor_close(cursor);
                                return execute_result_create(STATUS_ERROR, "Memory allocation failed", NULL, 0);
                            }
                            keys_to_update = new_keys;
                        }
                        keys_to_update[keys_count++] = row->values[schema->primary_key_index].data.integer_value;
                    }

                    row_free(row);
                }
            }

            cursor_advance(cursor);
        }
        cursor_close(cursor);
    }

    // Now update each collected key
    size_t rows_updated = 0;
    for (size_t i = 0; i < keys_count; i++) {
        BTreeKey key = keys_to_update[i];

        // Search for the row
        u8* payload = NULL;
        u32 payload_size = 0;
        Status search_status = btree_search(&btree, key, &payload, &payload_size);
        if (search_status != STATUS_SUCCESS) {
            continue;  // Skip if not found
        }

        // Deserialize row
        Row* row = row_deserialize(payload, schema);
        free(payload);

        if (!row) {
            continue;
        }

        // Update the column value
        if (row->values[update_col_index].type == TYPE_TEXT && row->values[update_col_index].data.text_value) {
            free(row->values[update_col_index].data.text_value);
        }

        row->values[update_col_index].type = node->new_value->type;
        if (node->new_value->type == TYPE_INTEGER) {
            row->values[update_col_index].data.integer_value = node->new_value->data.integer_value;
        } else if (node->new_value->type == TYPE_TEXT) {
            row->values[update_col_index].data.text_value = node->new_value->data.text_value ?
                                                             strdup(node->new_value->data.text_value) : NULL;
        }

        // Serialize updated row
        u8* buffer = malloc(schema->row_size);
        if (!buffer) {
            row_free(row);
            continue;
        }

        Status serialize_status = row_serialize(row, schema, buffer);
        if (serialize_status != STATUS_SUCCESS) {
            free(buffer);
            row_free(row);
            continue;
        }

        // Delete old entry and insert new one
        Status delete_status = btree_delete(&btree, key);
        if (delete_status == STATUS_SUCCESS) {
            Status insert_status = btree_insert(&btree, key, buffer, schema->row_size);
            if (insert_status == STATUS_SUCCESS) {
                rows_updated++;
            }
        }

        // Update root page in case of split
        entry->root_page = btree.root_page_num;

        free(buffer);
        row_free(row);
    }

    free(keys_to_update);

    // Flush buffer pool to ensure changes are written
    buffer_pool_flush(executor->pager->buffer_pool);

    char success_msg[256];
    snprintf(success_msg, sizeof(success_msg),
             "%zu row(s) updated in table '%s'", rows_updated, node->table_name);
    return execute_result_create(STATUS_SUCCESS, success_msg, NULL, rows_updated);
}

ExecuteResult* execute_delete(Executor* executor, DeleteNode* node) {
    if (!executor || !node) {
        return execute_result_create(STATUS_ERROR, "Invalid parameters", NULL, 0);
    }

    // Find table in catalog
    TableEntry* entry = catalog_find_table(executor->catalog, node->table_name);
    if (!entry) {
        char error_msg[256];
        snprintf(error_msg, sizeof(error_msg), "Table '%s' does not exist", node->table_name);
        return execute_result_create(STATUS_ERROR, error_msg, NULL, 0);
    }

    TableSchema* schema = entry->schema;

    // Scan B-tree and collect keys to delete
    BTree btree;
    btree.pager = executor->pager;
    btree.root_page_num = entry->root_page;

    // Collect keys to delete (avoid modifying during iteration)
    BTreeKey* keys_to_delete = NULL;
    size_t keys_capacity = 16;
    size_t keys_count = 0;
    keys_to_delete = malloc(keys_capacity * sizeof(BTreeKey));
    if (!keys_to_delete) {
        return execute_result_create(STATUS_ERROR, "Memory allocation failed", NULL, 0);
    }

    Cursor* cursor = NULL;
    Status cursor_status = cursor_create(&btree, &cursor);
    if (cursor_status == STATUS_SUCCESS) {
        while (!cursor_at_end(cursor)) {
            // Get payload from current cell
            u8* payload = NULL;
            u32 payload_size = 0;

            Status value_status = cursor_get_value(cursor, &payload, &payload_size);
            if (value_status == STATUS_SUCCESS) {
                // Deserialize row
                Row* row = row_deserialize(payload, schema);
                free(payload);

                if (row) {
                    // Evaluate WHERE clause
                    bool should_delete = where_evaluate(node->where, row, schema);

                    if (should_delete) {
                        // Add key to delete list
                        if (keys_count >= keys_capacity) {
                            keys_capacity *= 2;
                            BTreeKey* new_keys = realloc(keys_to_delete, keys_capacity * sizeof(BTreeKey));
                            if (!new_keys) {
                                free(keys_to_delete);
                                row_free(row);
                                cursor_close(cursor);
                                return execute_result_create(STATUS_ERROR, "Memory allocation failed", NULL, 0);
                            }
                            keys_to_delete = new_keys;
                        }
                        keys_to_delete[keys_count++] = row->values[schema->primary_key_index].data.integer_value;
                    }

                    row_free(row);
                }
            }

            cursor_advance(cursor);
        }
        cursor_close(cursor);
    }

    // Now delete each collected key
    size_t rows_deleted = 0;
    for (size_t i = 0; i < keys_count; i++) {
        BTreeKey key = keys_to_delete[i];

        Status delete_status = btree_delete(&btree, key);
        if (delete_status == STATUS_SUCCESS) {
            rows_deleted++;
        }

        // Update catalog's root page in case of structural changes
        entry->root_page = btree.root_page_num;
    }

    free(keys_to_delete);

    // Flush buffer pool to ensure changes are written
    buffer_pool_flush(executor->pager->buffer_pool);

    char success_msg[256];
    snprintf(success_msg, sizeof(success_msg),
             "%zu row(s) deleted from table '%s'", rows_deleted, node->table_name);
    return execute_result_create(STATUS_SUCCESS, success_msg, NULL, rows_deleted);
}
