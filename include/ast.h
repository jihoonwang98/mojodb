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
    AST_CREATE_INDEX,   // CREATE INDEX DDL (P5.2)
    AST_DROP_INDEX,     // DROP INDEX DDL (P5.2)
    AST_UPDATE,
    AST_DELETE,

    /* WHERE clause expression nodes */
    AST_IDENTIFIER,     // Column reference
    AST_LITERAL,        // Literal value (integer/text)
    AST_CONDITION,      // Binary comparison (left OP right)
    AST_LOGICAL_OP,     // Logical operation (AND/OR)

    /* JOIN clause nodes (P4.2) */
    AST_JOIN_CLAUSE,           // JOIN operation with table and ON condition
    AST_QUALIFIED_IDENTIFIER   // table.column reference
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
 * WHERE Clause Expression Nodes
 * ============================================================ */

/**
 * Identifier Node (for WHERE column references)
 *
 * Represents a column name in WHERE expressions.
 * Example: "age" in "age > 20"
 */
typedef struct {
    ASTNodeType type;          // Must be AST_IDENTIFIER
    char* name;                // Column name (dynamically allocated)
} IdentifierNode;

/**
 * Qualified Identifier Node (for JOIN table.column references)
 *
 * Represents a table-qualified column name.
 * Example: "users.id", "orders.user_id"
 *
 * For unqualified columns, table_name is NULL.
 */
typedef struct {
    ASTNodeType type;          // Must be AST_QUALIFIED_IDENTIFIER
    char* table_name;          // Table name (NULL = unqualified)
    char* column_name;         // Column name (dynamically allocated)
} QualifiedIdentifierNode;

/**
 * Literal Node (for WHERE constant values)
 *
 * Represents a constant value in WHERE expressions.
 * Example: 20 in "age > 20", 'Alice' in "name = 'Alice'"
 */
typedef struct {
    ASTNodeType type;          // Must be AST_LITERAL
    Value* value;              // Literal value (ownership transferred)
} LiteralNode;

/**
 * Condition Node (for binary comparisons)
 *
 * Represents: <operand> <operator> <operand>
 * Example: "age > 20", "name = 'Alice'"
 *
 * Operands can be:
 * - AST_IDENTIFIER (column reference)
 * - AST_LITERAL (constant value)
 */
typedef struct {
    ASTNodeType type;          // Must be AST_CONDITION
    union ASTNode* left_operand;   // Left operand (IDENTIFIER or LITERAL)
    TokenType operator;        // Comparison operator (=, !=, <, >, <=, >=)
    union ASTNode* right_operand;  // Right operand (IDENTIFIER or LITERAL)
} ConditionNode;

/**
 * Logical Operator Node (for AND/OR)
 *
 * Represents: <condition> AND/OR <condition>
 * Example: "age > 20 AND name = 'Alice'"
 *
 * Operands can be:
 * - AST_CONDITION (simple comparison)
 * - AST_LOGICAL_OP (nested logical expression)
 */
typedef struct {
    ASTNodeType type;          // Must be AST_LOGICAL_OP
    union ASTNode* left_condition;   // Left expression
    TokenType operator;        // Logical operator (TOKEN_AND, TOKEN_OR, TOKEN_그리고, TOKEN_또는)
    union ASTNode* right_condition;  // Right expression
} LogicalOpNode;

/* ============================================================
 * AST Node Structures
 * ============================================================ */

/**
 * JOIN Clause Node (for JOIN operations)
 *
 * Represents a single JOIN operation with ON condition.
 * Supports chaining for multiple JOINs via 'next' pointer.
 *
 * Example: "INNER JOIN orders ON users.id = orders.user_id"
 * Korean: "orders를 users.id = orders.user_id로 결합하여"
 */
typedef struct JoinClauseNode {
    ASTNodeType type;              // Must be AST_JOIN_CLAUSE
    char* table_name;              // Joined table name (e.g., "orders")
    union ASTNode* on_condition;   // ON clause condition (AST expression tree)
    struct JoinClauseNode* next;   // Next JOIN in chain (NULL = last)
} JoinClauseNode;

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
    char* table_name;          // Primary/left table name
    JoinClauseNode* join_clause;  // JOIN clause chain (NULL = no JOIN)
    union ASTNode* where;      // WHERE expression (NULL = no condition)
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
 * CREATE INDEX AST Node (P5.2)
 *
 * Represents: CREATE [UNIQUE] INDEX index_name ON table_name(column_name);
 */
typedef struct {
    ASTNodeType type;          // Must be AST_CREATE_INDEX
    char* index_name;          // Index name (e.g., "idx_age")
    char* table_name;          // Table being indexed (e.g., "users")
    char* column_name;         // Column being indexed (e.g., "age")
    bool is_unique;            // UNIQUE constraint flag
} CreateIndexNode;

/**
 * DROP INDEX AST Node (P5.2)
 *
 * Represents: DROP INDEX index_name;
 */
typedef struct {
    ASTNodeType type;          // Must be AST_DROP_INDEX
    char* index_name;          // Index name to drop (e.g., "idx_age")
} DropIndexNode;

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
    union ASTNode* where;      // WHERE expression (NULL = update all rows)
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
    union ASTNode* where;      // WHERE expression (NULL = delete all rows)
} DeleteNode;

/**
 * Base AST Node (union of all node types)
 *
 * This allows treating all AST nodes polymorphically.
 */
typedef union ASTNode {
    ASTNodeType type;          // First field in all nodes

    /* Statement nodes */
    CreateTableNode create_table;
    InsertNode insert;
    SelectNode select;
    DropTableNode drop_table;
    CreateIndexNode create_index;  // P5.2
    DropIndexNode drop_index;      // P5.2
    UpdateNode update;
    DeleteNode delete_node;

    /* WHERE expression nodes */
    IdentifierNode identifier;
    LiteralNode literal;
    ConditionNode condition;
    LogicalOpNode logical_op;

    /* JOIN clause nodes (P4.2) */
    JoinClauseNode join_clause;
    QualifiedIdentifierNode qualified_identifier;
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
 * WHERE Expression Node Functions
 * ============================================================ */

/**
 * Create an identifier node (column reference).
 *
 * @param name Column name (will be copied)
 * @return Newly allocated IdentifierNode (caller must free with ast_free)
 */
IdentifierNode* identifier_node_create(const char* name);

/**
 * Create a literal node (constant value).
 *
 * @param value Value (ownership transferred)
 * @return Newly allocated LiteralNode (caller must free with ast_free)
 */
LiteralNode* literal_node_create(Value* value);

/**
 * Create a condition node (binary comparison).
 *
 * @param left_operand Left operand (IDENTIFIER or LITERAL, ownership transferred)
 * @param operator Comparison operator (TOKEN_EQUALS, TOKEN_GT, etc.)
 * @param right_operand Right operand (IDENTIFIER or LITERAL, ownership transferred)
 * @return Newly allocated ConditionNode (caller must free with ast_free)
 */
ConditionNode* condition_node_create(ASTNode* left_operand,
                                      TokenType operator,
                                      ASTNode* right_operand);

/**
 * Create a logical operator node (AND/OR).
 *
 * @param left_condition Left expression (CONDITION or LOGICAL_OP, ownership transferred)
 * @param operator Logical operator (TOKEN_AND, TOKEN_OR, TOKEN_그리고, TOKEN_또는)
 * @param right_condition Right expression (CONDITION or LOGICAL_OP, ownership transferred)
 * @return Newly allocated LogicalOpNode (caller must free with ast_free)
 */
LogicalOpNode* logical_op_node_create(ASTNode* left_condition,
                                       TokenType operator,
                                       ASTNode* right_condition);

/**
 * Create a qualified identifier node (table.column).
 *
 * @param table_name Table name (NULL for unqualified)
 * @param column_name Column name (required)
 * @return Newly allocated node, or NULL on error
 */
QualifiedIdentifierNode* qualified_identifier_node_create(
    const char* table_name,
    const char* column_name
);

/**
 * Create a JOIN clause node.
 *
 * @param table_name Joined table name (required)
 * @param on_condition ON clause condition (AST expression tree, ownership transferred)
 * @return Newly allocated node, or NULL on error
 */
JoinClauseNode* join_clause_node_create(
    const char* table_name,
    ASTNode* on_condition
);

/**
 * Append a JOIN clause to a chain.
 *
 * @param chain Head of JOIN chain (modified in place)
 * @param new_join JOIN clause to append
 * @return Head of chain (for convenience)
 */
JoinClauseNode* join_clause_chain_append(
    JoinClauseNode* chain,
    JoinClauseNode* new_join
);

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
 * @param join_clause JOIN clause chain (NULL = no JOIN, ownership transferred)
 * @param where WHERE expression (NULL = no condition, ownership transferred)
 * @return Newly allocated SelectNode (caller must free with ast_free)
 */
SelectNode* select_node_create(char** columns,
                                size_t column_count,
                                const char* table_name,
                                JoinClauseNode* join_clause,
                                ASTNode* where);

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
 * CreateIndexNode Functions (P5.2)
 * ============================================================ */

/**
 * Create a CREATE INDEX AST node.
 *
 * @param index_name Index name (will be copied)
 * @param table_name Table name (will be copied)
 * @param column_name Column name (will be copied)
 * @param is_unique UNIQUE constraint flag
 * @return Newly allocated CreateIndexNode (caller must free with ast_free)
 */
CreateIndexNode* create_index_node_create(const char* index_name,
                                          const char* table_name,
                                          const char* column_name,
                                          bool is_unique);

/* ============================================================
 * DropIndexNode Functions (P5.2)
 * ============================================================ */

/**
 * Create a DROP INDEX AST node.
 *
 * @param index_name Index name (will be copied)
 * @return Newly allocated DropIndexNode (caller must free with ast_free)
 */
DropIndexNode* drop_index_node_create(const char* index_name);

/* ============================================================
 * UpdateNode Functions
 * ============================================================ */

/**
 * Create an UPDATE AST node.
 *
 * @param table_name Table name (will be copied)
 * @param column_name Column to update (will be copied)
 * @param new_value New value (ownership transferred)
 * @param where WHERE expression (NULL = update all rows, ownership transferred)
 * @return Newly allocated UpdateNode (caller must free with ast_free)
 */
UpdateNode* update_node_create(const char* table_name,
                                const char* column_name,
                                Value* new_value,
                                ASTNode* where);

/* ============================================================
 * DeleteNode Functions
 * ============================================================ */

/**
 * Create a DELETE AST node.
 *
 * @param table_name Table name (will be copied)
 * @param where WHERE expression (NULL = delete all rows, ownership transferred)
 * @return Newly allocated DeleteNode (caller must free with ast_free)
 */
DeleteNode* delete_node_create(const char* table_name,
                                ASTNode* where);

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
