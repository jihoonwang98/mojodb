#define _POSIX_C_SOURCE 200809L
#include "../include/repl.h"
#include "../include/parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define INPUT_BUFFER_SIZE 4096
#define MAX_STATEMENT_SIZE 16384

/* ============================================================
 * Helper Functions
 * ============================================================ */

/**
 * Check if a line ends with semicolon (ignoring trailing whitespace).
 */
static bool ends_with_semicolon(const char* line) {
    if (!line) return false;

    size_t len = strlen(line);
    // Trim trailing whitespace
    while (len > 0 && isspace((unsigned char)line[len - 1])) {
        len--;
    }

    return (len > 0 && line[len - 1] == ';');
}

/**
 * Check if input is a meta command (starts with '.').
 */
static bool is_meta_command(const char* input) {
    if (!input) return false;
    // Skip leading whitespace
    while (*input && isspace((unsigned char)*input)) {
        input++;
    }
    return (*input == '.');
}

/**
 * Execute a meta command and write output to file pointer.
 */
Status execute_meta_command_fp(REPL* repl, const char* input, FILE* fp) {
    if (!repl || !input || !fp) {
        return STATUS_INVALID_ARGUMENT;
    }

    // Skip leading whitespace and '.'
    while (*input && (isspace((unsigned char)*input) || *input == '.')) {
        input++;
    }

    // .exit - exit REPL
    if (strcmp(input, "exit") == 0 || strcmp(input, "quit") == 0) {
        fprintf(fp, "Goodbye!\n");
        repl->running = false;
        return STATUS_SUCCESS;
    }

    // .tables - list all tables
    else if (strcmp(input, "tables") == 0) {
        fprintf(fp, "Tables in database:\n");
        for (size_t i = 0; i < repl->catalog->table_count; i++) {
            fprintf(fp, "  %s\n", repl->catalog->tables[i].schema->table_name);
        }
        if (repl->catalog->table_count == 0) {
            fprintf(fp, "  (no tables)\n");
        }
        return STATUS_SUCCESS;
    }

    // .schema [table] - show table schema
    else if (strncmp(input, "schema", 6) == 0) {
        const char* table_name = input + 6;
        // Skip whitespace after "schema"
        while (*table_name && isspace((unsigned char)*table_name)) {
            table_name++;
        }

        if (strlen(table_name) == 0) {
            // Show all schemas
            for (size_t i = 0; i < repl->catalog->table_count; i++) {
                TableSchema* schema = repl->catalog->tables[i].schema;
                fprintf(fp, "CREATE TABLE %s (\n", schema->table_name);
                for (size_t j = 0; j < schema->column_count; j++) {
                    fprintf(fp, "  %s %s",
                           schema->columns[j].name,
                           schema->columns[j].type == TYPE_INTEGER ? "INTEGER" : "TEXT");
                    if (schema->columns[j].is_primary_key) {
                        fprintf(fp, " PRIMARY KEY");
                    }
                    if (j < schema->column_count - 1) {
                        fprintf(fp, ",");
                    }
                    fprintf(fp, "\n");
                }
                fprintf(fp, ");\n\n");
            }
            if (repl->catalog->table_count == 0) {
                fprintf(fp, "(no tables)\n");
            }
        } else {
            // Show specific table schema
            TableEntry* entry = catalog_find_table(repl->catalog, table_name);
            if (!entry) {
                fprintf(fp, "Error: Table '%s' not found\n", table_name);
                return STATUS_ERROR;
            }

            TableSchema* schema = entry->schema;
            fprintf(fp, "CREATE TABLE %s (\n", schema->table_name);
            for (size_t j = 0; j < schema->column_count; j++) {
                fprintf(fp, "  %s %s",
                       schema->columns[j].name,
                       schema->columns[j].type == TYPE_INTEGER ? "INTEGER" : "TEXT");
                if (schema->columns[j].is_primary_key) {
                    fprintf(fp, " PRIMARY KEY");
                }
                if (j < schema->column_count - 1) {
                    fprintf(fp, ",");
                }
                fprintf(fp, "\n");
            }
            fprintf(fp, ");\n");
        }
        return STATUS_SUCCESS;
    }

    // .help - show help
    else if (strcmp(input, "help") == 0) {
        fprintf(fp, "Meta commands:\n");
        fprintf(fp, "  .exit (or .quit)     Exit the REPL\n");
        fprintf(fp, "  .tables              List all tables\n");
        fprintf(fp, "  .schema [table]      Show table schema (all or specific)\n");
        fprintf(fp, "  .help                Show this help message\n");
        fprintf(fp, "\nSQL statements must end with semicolon (;)\n");
        return STATUS_SUCCESS;
    }

    // Unknown meta command
    else {
        fprintf(fp, "Unknown meta command: .%s\n", input);
        fprintf(fp, "Type .help for available commands\n");
        return STATUS_ERROR;
    }
}

/**
 * Execute a meta command (wrapper for stdout output).
 */
static Status execute_meta_command(REPL* repl, const char* input) {
    return execute_meta_command_fp(repl, input, stdout);
}

/* ============================================================
 * REPL Core Functions
 * ============================================================ */

Status repl_init(const char* db_filename, REPL** repl_out) {
    if (!db_filename || !repl_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    REPL* repl = malloc(sizeof(REPL));
    if (!repl) {
        return STATUS_NO_MEMORY;
    }

    // Initialize fields
    repl->db_filename = strdup(db_filename);
    repl->pager = NULL;
    repl->catalog = NULL;
    repl->executor = NULL;
    repl->running = true;

    // Open database
    Status status = pager_open(db_filename, &repl->pager);
    if (status != STATUS_SUCCESS) {
        free(repl->db_filename);
        free(repl);
        return status;
    }

    // Initialize catalog
    repl->catalog = catalog_init(repl->pager);
    if (!repl->catalog) {
        pager_close(repl->pager);
        free(repl->db_filename);
        free(repl);
        return STATUS_ERROR;
    }

    // Initialize executor
    repl->executor = executor_init(repl->catalog, repl->pager);
    if (!repl->executor) {
        catalog_free(repl->catalog);
        pager_close(repl->pager);
        free(repl->db_filename);
        free(repl);
        return STATUS_ERROR;
    }

    *repl_out = repl;
    return STATUS_SUCCESS;
}

Status repl_execute(REPL* repl, const char* sql) {
    if (!repl || !sql) {
        return STATUS_INVALID_ARGUMENT;
    }

    // Parse SQL
    Parser* parser = NULL;
    Status status = parser_init(sql, &parser);
    if (status != STATUS_SUCCESS) {
        printf("Parser initialization failed\n");
        return status;
    }

    ASTNode* ast = parser_parse(parser);
    if (!ast) {
        if (parser->error_count > 0 && parser->errors[0]) {
            printf("Syntax error: %s\n", parser->errors[0]->message);
        } else {
            printf("Syntax error: Unknown error\n");
        }
        parser_free(parser);
        return STATUS_ERROR;
    }

    // Execute AST
    ExecuteResult* result = executor_execute(repl->executor, ast);

    // Display result
    repl_display_result(result);

    // Cleanup
    execute_result_free(result);
    ast_free(ast);
    parser_free(parser);

    return STATUS_SUCCESS;
}

Status repl_run(REPL* repl) {
    if (!repl) {
        return STATUS_INVALID_ARGUMENT;
    }

    repl_display_welcome();

    char input_buffer[INPUT_BUFFER_SIZE];
    char statement_buffer[MAX_STATEMENT_SIZE];
    statement_buffer[0] = '\0';

    bool in_statement = false;

    while (repl->running) {
        // Display prompt
        repl_display_prompt(in_statement);

        // Read input
        if (!fgets(input_buffer, sizeof(input_buffer), stdin)) {
            // EOF or error
            if (feof(stdin)) {
                printf("\n");
                break;
            }
            continue;
        }

        // Remove newline
        size_t len = strlen(input_buffer);
        if (len > 0 && input_buffer[len - 1] == '\n') {
            input_buffer[len - 1] = '\0';
        }

        // Skip empty lines
        bool is_empty = true;
        for (size_t i = 0; input_buffer[i]; i++) {
            if (!isspace((unsigned char)input_buffer[i])) {
                is_empty = false;
                break;
            }
        }
        if (is_empty && !in_statement) {
            continue;
        }

        // Check for meta command (only if not in statement)
        if (!in_statement && is_meta_command(input_buffer)) {
            execute_meta_command(repl, input_buffer);
            continue;
        }

        // Append to statement buffer
        if (in_statement) {
            strncat(statement_buffer, " ", MAX_STATEMENT_SIZE - strlen(statement_buffer) - 1);
        }
        strncat(statement_buffer, input_buffer, MAX_STATEMENT_SIZE - strlen(statement_buffer) - 1);

        // Check if statement is complete (ends with semicolon)
        if (ends_with_semicolon(statement_buffer)) {
            // Execute complete statement
            repl_execute(repl, statement_buffer);

            // Reset statement buffer
            statement_buffer[0] = '\0';
            in_statement = false;
        } else {
            // Statement continues on next line
            in_statement = true;
        }
    }

    return STATUS_SUCCESS;
}

void repl_free(REPL* repl) {
    if (!repl) {
        return;
    }

    executor_free(repl->executor);
    catalog_free(repl->catalog);
    pager_close(repl->pager);
    free(repl->db_filename);
    free(repl);
}

/* ============================================================
 * Display Functions
 * ============================================================ */

void format_result(const ResultSet* result_set, FILE* fp) {
    if (!result_set || !fp) {
        return;
    }

    const ResultSet* rs = result_set;

    // Calculate column widths
    size_t* col_widths = malloc(rs->column_count * sizeof(size_t));
    if (!col_widths) {
        return;
    }

    // Initialize with column name lengths
    for (size_t i = 0; i < rs->column_count; i++) {
        col_widths[i] = strlen(rs->column_names[i]);
    }

    // Check data widths
    for (size_t row = 0; row < rs->row_count; row++) {
        for (size_t col = 0; col < rs->column_count; col++) {
            Value* val = rs->rows[row][col];
            size_t width = 0;

            if (val->type == TYPE_INTEGER) {
                char buf[32];
                snprintf(buf, sizeof(buf), "%lld", (long long)val->data.integer_value);
                width = strlen(buf);
            } else if (val->type == TYPE_TEXT) {
                width = val->data.text_value ? strlen(val->data.text_value) : 4; // "NULL"
            }

            if (width > col_widths[col]) {
                col_widths[col] = width;
            }
        }
    }

    // Print header border
    fprintf(fp, "+");
    for (size_t i = 0; i < rs->column_count; i++) {
        for (size_t j = 0; j < col_widths[i] + 2; j++) {
            fprintf(fp, "-");
        }
        fprintf(fp, "+");
    }
    fprintf(fp, "\n");

    // Print column headers
    fprintf(fp, "|");
    for (size_t i = 0; i < rs->column_count; i++) {
        fprintf(fp, " %-*s |", (int)col_widths[i], rs->column_names[i]);
    }
    fprintf(fp, "\n");

    // Print header separator
    fprintf(fp, "+");
    for (size_t i = 0; i < rs->column_count; i++) {
        for (size_t j = 0; j < col_widths[i] + 2; j++) {
            fprintf(fp, "-");
        }
        fprintf(fp, "+");
    }
    fprintf(fp, "\n");

    // Print data rows
    for (size_t row = 0; row < rs->row_count; row++) {
        fprintf(fp, "|");
        for (size_t col = 0; col < rs->column_count; col++) {
            Value* val = rs->rows[row][col];

            if (val->type == TYPE_INTEGER) {
                fprintf(fp, " %*lld |", (int)col_widths[col], (long long)val->data.integer_value);
            } else if (val->type == TYPE_TEXT) {
                const char* text = val->data.text_value ? val->data.text_value : "NULL";
                fprintf(fp, " %-*s |", (int)col_widths[col], text);
            }
        }
        fprintf(fp, "\n");
    }

    // Print bottom border
    fprintf(fp, "+");
    for (size_t i = 0; i < rs->column_count; i++) {
        for (size_t j = 0; j < col_widths[i] + 2; j++) {
            fprintf(fp, "-");
        }
        fprintf(fp, "+");
    }
    fprintf(fp, "\n");

    // Print row count
    fprintf(fp, "(%zu row%s)\n", rs->row_count, rs->row_count == 1 ? "" : "s");

    free(col_widths);
}

void repl_display_result(const ExecuteResult* result) {
    if (!result) {
        return;
    }

    if (result->status != STATUS_SUCCESS) {
        printf("Error: %s\n", result->message ? result->message : "Unknown error");
        return;
    }

    // Display success message
    if (result->message) {
        printf("%s\n", result->message);
    }

    // Display result set if present
    if (result->result_set && result->result_set->row_count > 0) {
        format_result(result->result_set, stdout);
    }
}

void repl_display_welcome(void) {
    printf("MojoDB version 0.2.0 (Phase 2)\n");
    printf("Enter SQL statements terminated with a semicolon (;)\n");
    printf("Type .help for meta commands\n");
    printf("\n");
}

void repl_display_prompt(bool multi_line) {
    if (multi_line) {
        printf("      -> ");
    } else {
        printf("mojodb> ");
    }
    fflush(stdout);
}
