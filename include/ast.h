#ifndef MOJODB_AST_H
#define MOJODB_AST_H

#include "common.h"
#include "tokenizer.h"

/*
 * MojoDB Abstract Syntax Tree (AST)
 *
 * Represents parsed SQL statements as tree structures.
 * Both English and Korean SQL parsers generate the same AST structure.
 */

/* ============================================================
 * AST Node Types
 * ============================================================ */

typedef enum {
    AST_CREATE_TABLE,
    AST_INSERT,
    AST_SELECT,
    AST_DROP_TABLE,
    AST_UPDATE,
    AST_DELETE
} ASTNodeType;

/* ============================================================
 * Value Structure (for INSERT/WHERE)
 * ============================================================ */

typedef struct {
    DataType type;             // TYPE_INTEGER or TYPE_TEXT
    union {
        i64 integer_value;     // For TYPE_INTEGER
        char* text_value;      // For TYPE_TEXT (dynamically allocated)
    } data;
} Value;

/* ============================================================
 * Column Definition (for CREATE TABLE)
 * ============================================================ */

typedef struct {
    char* column_name;         // Column name (dynamically allocated)
    DataType type;             // TYPE_INTEGER or TYPE_TEXT
    bool is_primary_key;       // True if this is the primary key
} ColumnDef;

/* ============================================================
 * WHERE Clause (for SELECT)
 * ============================================================ */

typedef struct {
    char* column_name;         // Column to compare (dynamically allocated)
    TokenType operator;        // TOKEN_EQUALS, TOKEN_GT, TOKEN_LT, etc.
    Value* value;              // Value to compare against
} WhereClause;

/* ============================================================
 * AST Node Structures
 * ============================================================ */

/**
 * CREATE TABLE AST Node
 *
 * Represents: CREATE TABLE table_name (col1 type, col2 type, ...)
 * Or: table_name 테이블 생성 (col1 타입, col2 타입, ...)
 */
typedef struct {
    ASTNodeType type;          // Must be AST_CREATE_TABLE
    char* table_name;          // Table name (dynamically allocated)
    ColumnDef* columns;        // Array of column definitions
    size_t column_count;       // Number of columns
} CreateTableNode;

/**
 * INSERT AST Node
 *
 * Represents: INSERT INTO table_name VALUES (val1, val2, ...)
 * Or: table_name에 (val1, val2, ...) 삽입
 */
typedef struct {
    ASTNodeType type;          // Must be AST_INSERT
    char* table_name;          // Table name (dynamically allocated)
    char** columns;            // Column names (NULL = all columns)
    size_t column_count;       // Number of columns (0 = all)
    Value** values;            // Array of values to insert
    size_t value_count;        // Number of values
} InsertNode;

/**
 * SELECT AST Node
 *
 * Represents: SELECT col1, col2 FROM table_name WHERE condition
 * Or: table_name에서 condition인 col1, col2 조회
 */
typedef struct {
    ASTNodeType type;          // Must be AST_SELECT
    char** columns;            // Column names (NULL = *, all columns)
    size_t column_count;       // Number of columns (0 = all)
    char* table_name;          // Table name (dynamically allocated)
    WhereClause* where;        // WHERE clause (NULL = no condition)
} SelectNode;

/**
 * DROP TABLE AST Node
 *
 * Represents: DROP TABLE table_name
 */
typedef struct {
    ASTNodeType type;          // Must be AST_DROP_TABLE
    char* table_name;          // Table name (dynamically allocated)
} DropTableNode;

/**
 * UPDATE AST Node
 *
 * Represents: UPDATE table_name SET column = value WHERE condition
 * Or: table_name에서 condition인 것/컬럼의 column을 value로 수정
 */
typedef struct {
    ASTNodeType type;          // Must be AST_UPDATE
    char* table_name;          // Table name (dynamically allocated)
    char* column_name;         // Column to update (dynamically allocated)
    Value* new_value;          // New value (ownership transferred)
    WhereClause* where;        // WHERE clause (NULL = update all rows)
} UpdateNode;

/**
 * DELETE AST Node
 *
 * Represents: DELETE FROM table_name WHERE condition
 * Or: table_name에서 condition인 것/컬럼 삭제
 */
typedef struct {
    ASTNodeType type;          // Must be AST_DELETE
    char* table_name;          // Table name (dynamically allocated)
    WhereClause* where;        // WHERE clause (NULL = delete all rows)
} DeleteNode;

/**
 * Base AST Node (union of all node types)
 *
 * This allows treating all AST nodes polymorphically.
 */
typedef union {
    ASTNodeType type;          // First field in all nodes
    CreateTableNode create_table;
    InsertNode insert;
    SelectNode select;
    DropTableNode drop_table;
    UpdateNode update;
    DeleteNode delete_node;
} ASTNode;

/* ============================================================
 * Value Functions
 * ============================================================ */

/**
 * Create an integer value.
 *
 * @param value Integer value
 * @return Newly allocated Value (caller must free with value_free)
 */
Value* value_create_integer(i64 value);

/**
 * Create a text value.
 *
 * @param text Text value (will be copied)
 * @return Newly allocated Value (caller must free with value_free)
 */
Value* value_create_text(const char* text);

/**
 * Free a value.
 *
 * @param value Value to free
 */
void value_free(Value* value);

/* ============================================================
 * ColumnDef Functions
 * ============================================================ */

/**
 * Create a column definition.
 *
 * @param name Column name (will be copied)
 * @param type Data type (TYPE_INTEGER or TYPE_TEXT)
 * @param is_primary_key True if this is the primary key
 * @return Newly allocated ColumnDef (caller must free with column_def_free)
 */
ColumnDef* column_def_create(const char* name, DataType type, bool is_primary_key);

/**
 * Free a column definition.
 *
 * @param col Column definition to free
 */
void column_def_free(ColumnDef* col);

/* ============================================================
 * WhereClause Functions
 * ============================================================ */

/**
 * Create a WHERE clause.
 *
 * @param column_name Column name (will be copied)
 * @param operator Comparison operator (TOKEN_EQUALS, TOKEN_GT, etc.)
 * @param value Value to compare (ownership transferred)
 * @return Newly allocated WhereClause (caller must free with where_clause_free)
 */
WhereClause* where_clause_create(const char* column_name, TokenType operator, Value* value);

/**
 * Free a WHERE clause.
 *
 * @param where WHERE clause to free
 */
void where_clause_free(WhereClause* where);

/* ============================================================
 * CreateTableNode Functions
 * ============================================================ */

/**
 * Create a CREATE TABLE AST node.
 *
 * @param table_name Table name (will be copied)
 * @param columns Array of column definitions (ownership transferred)
 * @param column_count Number of columns
 * @return Newly allocated CreateTableNode (caller must free with ast_free)
 */
CreateTableNode* create_table_node_create(const char* table_name,
                                           ColumnDef* columns,
                                           size_t column_count);

/* ============================================================
 * InsertNode Functions
 * ============================================================ */

/**
 * Create an INSERT AST node.
 *
 * @param table_name Table name (will be copied)
 * @param columns Column names (NULL = all columns, will be copied)
 * @param column_count Number of columns (0 = all)
 * @param values Array of values (ownership transferred)
 * @param value_count Number of values
 * @return Newly allocated InsertNode (caller must free with ast_free)
 */
InsertNode* insert_node_create(const char* table_name,
                                char** columns,
                                size_t column_count,
                                Value** values,
                                size_t value_count);

/* ============================================================
 * SelectNode Functions
 * ============================================================ */

/**
 * Create a SELECT AST node.
 *
 * @param columns Column names (NULL = *, will be copied)
 * @param column_count Number of columns (0 = all)
 * @param table_name Table name (will be copied)
 * @param where WHERE clause (NULL = no condition, ownership transferred)
 * @return Newly allocated SelectNode (caller must free with ast_free)
 */
SelectNode* select_node_create(char** columns,
                                size_t column_count,
                                const char* table_name,
                                WhereClause* where);

/* ============================================================
 * DropTableNode Functions
 * ============================================================ */

/**
 * Create a DROP TABLE AST node.
 *
 * @param table_name Table name (will be copied)
 * @return Newly allocated DropTableNode (caller must free with ast_free)
 */
DropTableNode* drop_table_node_create(const char* table_name);

/* ============================================================
 * UpdateNode Functions
 * ============================================================ */

/**
 * Create an UPDATE AST node.
 *
 * @param table_name Table name (will be copied)
 * @param column_name Column to update (will be copied)
 * @param new_value New value (ownership transferred)
 * @param where WHERE clause (NULL = update all rows, ownership transferred)
 * @return Newly allocated UpdateNode (caller must free with ast_free)
 */
UpdateNode* update_node_create(const char* table_name,
                                const char* column_name,
                                Value* new_value,
                                WhereClause* where);

/* ============================================================
 * DeleteNode Functions
 * ============================================================ */

/**
 * Create a DELETE AST node.
 *
 * @param table_name Table name (will be copied)
 * @param where WHERE clause (NULL = delete all rows, ownership transferred)
 * @return Newly allocated DeleteNode (caller must free with ast_free)
 */
DeleteNode* delete_node_create(const char* table_name,
                                WhereClause* where);

/* ============================================================
 * Generic AST Functions
 * ============================================================ */

/**
 * Free any AST node.
 *
 * This function inspects the node type and calls the appropriate free function.
 *
 * @param node AST node to free
 */
void ast_free(ASTNode* node);

/**
 * Get string representation of AST node type (for debugging).
 *
 * @param type AST node type
 * @return String representation
 */
const char* ast_node_type_name(ASTNodeType type);

#endif /* MOJODB_AST_H */
