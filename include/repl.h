#ifndef MOJODB_REPL_H
#define MOJODB_REPL_H

#include "common.h"
#include "catalog.h"
#include "executor.h"
#include "parser.h"
#include "pager.h"
#include <stdio.h>

/*
 * MojoDB REPL (Read-Eval-Print Loop)
 *
 * Interactive SQL interface for MojoDB.
 * Supports multi-line input, statement completion detection, and meta commands.
 */

/* ============================================================
 * REPL Structure
 * ============================================================ */

/**
 * REPL context structure.
 *
 * Holds database connection, executor, and REPL state.
 */
typedef struct {
    char* db_filename;          // Database filename
    Pager* pager;               // Pager instance
    Catalog* catalog;           // Table catalog
    Executor* executor;         // Query executor
    bool running;               // REPL running flag
} REPL;

/* ============================================================
 * REPL Functions
 * ============================================================ */

/**
 * Initialize REPL with a database file.
 *
 * Opens or creates the database file and initializes all components.
 *
 * @param db_filename Database file path
 * @param repl_out Output pointer for REPL instance
 * @return STATUS_SUCCESS or error status
 */
Status repl_init(const char* db_filename, REPL** repl_out);

/**
 * Run the main REPL loop.
 *
 * Reads user input, executes SQL statements, and displays results.
 * Continues until user exits with .exit or EOF.
 *
 * @param repl REPL instance
 * @return STATUS_SUCCESS or error status
 */
Status repl_run(REPL* repl);

/**
 * Execute a single SQL statement.
 *
 * Parses and executes the SQL, then displays the result.
 *
 * @param repl REPL instance
 * @param sql SQL statement to execute
 * @return STATUS_SUCCESS or error status
 */
Status repl_execute(REPL* repl, const char* sql);

/**
 * Clean up and free REPL resources.
 *
 * Closes database, frees all resources.
 *
 * @param repl REPL instance to free
 */
void repl_free(REPL* repl);

/* ============================================================
 * Display Functions
 * ============================================================ */

/**
 * Format result set as a table and write to file pointer.
 *
 * Creates formatted table with:
 * - Column headers with proper alignment
 * - Separator lines using +, -, | characters
 * - Data rows with values aligned by column
 * - Row count summary at the end
 *
 * Handles empty result sets, NULL values, and varying column widths.
 *
 * @param result_set Result set to format (can be NULL)
 * @param fp File pointer to write output (typically stdout)
 */
void format_result(const ResultSet* result_set, FILE* fp);

/**
 * Display execution result to user.
 *
 * Shows result set as formatted table or displays error message.
 *
 * @param result Execution result to display
 */
void repl_display_result(const ExecuteResult* result);

/**
 * Display welcome message.
 */
void repl_display_welcome(void);

/**
 * Display prompt for user input.
 *
 * @param multi_line True if continuing multi-line statement
 */
void repl_display_prompt(bool multi_line);

/* ============================================================
 * Meta Command Functions
 * ============================================================ */

/**
 * Execute a meta command and write output to file pointer.
 *
 * Meta commands start with '.' and don't require semicolons:
 * - .exit / .quit: Exit the REPL
 * - .tables: List all tables in database
 * - .schema [table]: Show table schema (all or specific)
 * - .help: Show available meta commands
 *
 * @param repl REPL instance
 * @param input Meta command string (with or without leading '.')
 * @param fp File pointer for output (typically stdout or tmpfile)
 * @return STATUS_SUCCESS or STATUS_ERROR
 */
Status execute_meta_command_fp(REPL* repl, const char* input, FILE* fp);

#endif /* MOJODB_REPL_H */
