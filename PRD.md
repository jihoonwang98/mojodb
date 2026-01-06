# MojoDB - Product Requirements Document

**Version**: 0.1.0
**Author**: mojo
**Last Updated**: 2026-01-06
**Purpose**: Learning DBMS internals / Graduation project

---

## 1. Project Overview

### 1.1 Vision
MojoDB is a lightweight, educational database management system (DBMS) inspired by SQLite. The project aims to provide hands-on experience with core DBMS concepts by implementing a functional relational database from scratch in C.

### 1.2 Goals
- Demonstrate deep understanding of DBMS internal architecture
- Implement a working storage engine with B-tree data structures
- Build a SQL parser and query executor from scratch
- Create a practical graduation project showcasing systems programming skills
- Produce clean, well-documented code suitable for educational purposes

### 1.3 Target Scope
MojoDB focuses on **extended SQL capabilities** with emphasis on:
- Storage engine fundamentals (B-tree, paging)
- Query processing (parsing, planning, execution)
- Index-based query optimization
- Basic relational operations (WHERE, JOIN)

---

## 2. Functional Requirements

### 2.1 Data Definition Language (DDL)

#### CREATE TABLE
```sql
CREATE TABLE table_name (
    column1 INTEGER PRIMARY KEY,
    column2 TEXT,
    column3 INTEGER
);
```
- Support multiple columns with basic data types
- Support PRIMARY KEY constraint
- Enforce column name uniqueness within a table

#### DROP TABLE
```sql
DROP TABLE table_name;
```
- Remove table and all associated data
- Remove all indexes associated with the table

#### CREATE INDEX
```sql
CREATE INDEX index_name ON table_name(column_name);
```
- Create B-tree index on specified column
- Auto-create index for PRIMARY KEY columns

#### DROP INDEX
```sql
DROP INDEX index_name;
```
- Remove specified index from the database

### 2.2 Data Manipulation Language (DML)

#### INSERT
```sql
INSERT INTO table_name VALUES (value1, value2, value3);
INSERT INTO table_name (column1, column3) VALUES (value1, value3);
```
- Support full row insertion
- Support partial column insertion with column specification

#### SELECT
```sql
SELECT * FROM table_name;
SELECT column1, column2 FROM table_name;
SELECT * FROM table_name WHERE column1 = 100;
SELECT * FROM table_name WHERE column1 > 50 AND column2 = 'text';
```
- Support column selection (wildcard and specific columns)
- Support WHERE clause with comparison operators
- Support logical operators (AND, OR)

#### UPDATE
```sql
UPDATE table_name SET column1 = value WHERE condition;
```
- Update rows matching WHERE condition
- Support single column updates

#### DELETE
```sql
DELETE FROM table_name WHERE condition;
```
- Delete rows matching WHERE condition
- Support unconditional deletion (all rows)

#### JOIN
```sql
SELECT * FROM table1 INNER JOIN table2 ON table1.id = table2.foreign_id;
```
- Support INNER JOIN operations
- Support ON clause for join conditions

### 2.3 Query Features

#### WHERE Clause Support
- **Comparison Operators**: `=`, `!=`, `<`, `>`, `<=`, `>=`
- **Logical Operators**: `AND`, `OR`
- **Expression Evaluation**: Integer and text comparisons

#### Index Usage
- Automatic index selection for WHERE clause optimization
- Use B-tree indexes to speed up equality and range queries

### 2.4 Data Types

#### INTEGER
- Signed 64-bit integers
- Range: -9,223,372,036,854,775,808 to 9,223,372,036,854,775,807
- Storage: 8 bytes

#### TEXT
- Variable-length strings
- Encoding: UTF-8
- Maximum length: 4KB per value

---

## 3. Technical Requirements

### 3.1 Storage Engine

#### B-tree Implementation
- **Structure**: Multi-level B-tree for efficient data storage and retrieval
- **Node Types**: Internal nodes and leaf nodes
- **Order**: Configurable (default: order 4 for educational clarity)
- **Operations**: Insert, search, delete, traverse
- **Balancing**: Automatic node splitting and merging

#### Paging System
- **Page Size**: 4KB (4096 bytes) fixed-size pages
- **Page Types**:
  - Metadata page (page 0)
  - Table leaf pages
  - Table internal pages
  - Index leaf pages
  - Index internal pages
- **Buffer Pool**: In-memory cache for frequently accessed pages
- **Page Management**: Free page tracking and allocation

#### File Format
- **Single-file Database**: All data stored in one `.db` file
- **Header**: Database metadata (page size, page count, schema version)
- **Schema Storage**: Table and index metadata
- **Data Layout**: B-tree structured data pages

#### Buffer Management
- **Cache Size**: Configurable (default: 100 pages in memory)
- **Eviction Policy**: LRU (Least Recently Used)
- **Write Strategy**: Write-through or periodic flush

### 3.2 Query Parser & Executor

#### SQL Parser
- **Tokenization**: Lexical analysis of SQL statements
- **Parsing**: Recursive descent or similar parsing technique
- **AST Generation**: Abstract Syntax Tree for query representation
- **Error Handling**: Syntax error detection and reporting

#### Query Planner
- **Table Access**: Sequential scan or index scan
- **Index Selection**: Choose appropriate index for WHERE clauses
- **Join Strategy**: Nested loop join implementation
- **Cost Estimation**: Basic cost model for plan selection

#### Query Executor
- **Execution Engine**: Interpret query plan and produce results
- **Result Set**: Return rows matching query criteria
- **Memory Management**: Efficient handling of intermediate results

### 3.3 Command-Line Interface (CLI/REPL)

#### Interactive Mode
```
mojodb> CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);
Table created successfully.

mojodb> INSERT INTO users VALUES (1, 'Alice');
1 row inserted.

mojodb> SELECT * FROM users;
id | name
---|-----
1  | Alice
1 row returned.
```

#### Features
- Read-Eval-Print Loop (REPL)
- Multi-line statement support
- Command history
- Meta-commands (`.tables`, `.schema`, `.exit`)

#### File Mode
```bash
./mojodb database.db < script.sql
```
- Execute SQL from file
- Batch processing support

---

## 4. Non-Functional Requirements

### 4.1 Performance
- **Scalability**: Handle tables with at least 10,000 rows efficiently
- **Query Speed**: Simple SELECT queries return in < 100ms for small tables
- **Index Performance**: Indexed queries should be noticeably faster than full scans

### 4.2 Reliability
- **Data Integrity**: Ensure data is correctly written to disk
- **Graceful Shutdown**: Flush buffers on clean exit
- **Error Recovery**: Handle disk I/O errors gracefully

### 4.3 Portability
- **Operating System**: Compile and run on Linux/Unix systems
- **Compiler**: Standard C99 or C11
- **Dependencies**: Minimal external dependencies (standard C library only)

### 4.4 Code Quality
- **Documentation**: Clear comments explaining algorithms and data structures
- **Modularity**: Clean separation of concerns (parser, executor, storage)
- **Readability**: Consistent coding style, meaningful variable names
- **Testing**: Unit tests for core components

---

## 5. System Architecture

### 5.1 Component Diagram

```
┌─────────────────────────────────────────────────────┐
│                   CLI/REPL Layer                    │
│  - User input handling                              │
│  - Result formatting and display                    │
└─────────────────┬───────────────────────────────────┘
                  │
┌─────────────────▼───────────────────────────────────┐
│                  SQL Parser Layer                   │
│  - Tokenizer (Lexer)                                │
│  - Parser (Syntax Analysis)                         │
│  - AST Generator                                    │
└─────────────────┬───────────────────────────────────┘
                  │
┌─────────────────▼───────────────────────────────────┐
│               Query Executor Layer                  │
│  - Query Planner                                    │
│  - Execution Engine                                 │
│  - Result Set Builder                               │
└─────────────────┬───────────────────────────────────┘
                  │
┌─────────────────▼───────────────────────────────────┐
│                Index Manager Layer                  │
│  - Index creation and deletion                      │
│  - Index lookup and traversal                       │
│  - Query optimization                               │
└─────────────────┬───────────────────────────────────┘
                  │
┌─────────────────▼───────────────────────────────────┐
│               B-tree Engine Layer                   │
│  - B-tree operations (insert, search, delete)       │
│  - Node management and balancing                    │
│  - Cursor abstraction                               │
└─────────────────┬───────────────────────────────────┘
                  │
┌─────────────────▼───────────────────────────────────┐
│                  Pager Layer                        │
│  - Page I/O (read/write)                            │
│  - Buffer pool management                           │
│  - Free page tracking                               │
└─────────────────────────────────────────────────────┘
```

### 5.2 Data Flow

1. **Query Input**: User enters SQL statement via CLI
2. **Parsing**: Parser converts SQL to AST
3. **Planning**: Query planner creates execution plan
4. **Execution**: Executor processes plan using storage engine
5. **Storage Access**: B-tree engine retrieves/modifies data via pager
6. **I/O**: Pager reads/writes pages from/to disk
7. **Result Return**: Results propagate back up to CLI for display

---

## 6. Implementation Phases

### Phase 1: Foundation - Pager and B-tree Storage Engine
**Goal**: Build the storage layer

**Deliverables**:
- Page structure and serialization
- File I/O operations
- B-tree implementation (insert, search)
- Basic buffer pool

**Success Criteria**:
- Can store and retrieve data using B-tree
- Persist data to disk file

---

### Phase 2: Basic SQL - Parser and CRUD
**Goal**: Enable basic database operations

**Deliverables**:
- SQL tokenizer and parser
- CREATE TABLE, INSERT, SELECT implementations
- Simple REPL interface

**Success Criteria**:
- Can create tables and insert data
- Can retrieve data with simple SELECT

---

### Phase 3: Query Filtering - WHERE Clause
**Goal**: Add conditional query support

**Deliverables**:
- WHERE clause parsing
- Comparison operator evaluation
- Logical operators (AND, OR)
- DELETE and UPDATE with WHERE

**Success Criteria**:
- Can filter query results
- Can conditionally update/delete rows

---

### Phase 4: Performance - Index Support
**Goal**: Optimize query performance

**Deliverables**:
- CREATE INDEX / DROP INDEX
- B-tree index implementation
- Index-based query execution
- Primary key auto-indexing

**Success Criteria**:
- Indexed queries show performance improvement
- Can create and use indexes

---

### Phase 5: Relations - JOIN Implementation
**Goal**: Support multi-table queries

**Deliverables**:
- INNER JOIN parsing
- Nested loop join algorithm
- Multi-table query execution

**Success Criteria**:
- Can join two tables
- Results correctly match join conditions

---

### Phase 6: Polish - Testing and Documentation
**Goal**: Prepare for submission

**Deliverables**:
- Comprehensive test suite
- User documentation / README
- Code documentation
- Performance benchmarks

**Success Criteria**:
- All tests pass
- Code is well-documented
- Project ready for presentation

---

## 7. Explicitly Out of Scope

The following features are **not** included in MojoDB v0.1 to maintain focus on core DBMS concepts:

### 7.1 Advanced Transaction Management
- ACID guarantees
- Multi-version concurrency control (MVCC)
- Transaction rollback
- Write-ahead logging (WAL)

### 7.2 Advanced SQL Features
- Subqueries
- OUTER JOIN, LEFT/RIGHT JOIN
- Aggregate functions (COUNT, SUM, AVG, etc.)
- GROUP BY and HAVING clauses
- ORDER BY and LIMIT
- Views
- Triggers
- Stored procedures

### 7.3 Advanced Data Types
- REAL / FLOAT / DOUBLE
- BLOB
- DATE / DATETIME / TIMESTAMP
- BOOLEAN
- NULL handling (may add basic support)

### 7.4 Multi-User Features
- Concurrency control
- Row-level locking
- Multi-user access
- Client-server architecture
- Network protocol

### 7.5 Advanced Optimizations
- Query optimization (beyond basic index usage)
- Statistics collection
- Adaptive query execution
- Join ordering optimization

---

## 8. Success Metrics

### 8.1 Functional Completeness
- [ ] All DDL operations work correctly
- [ ] All DML operations work correctly
- [ ] WHERE clause supports all specified operators
- [ ] INNER JOIN works for two-table queries
- [ ] Indexes improve query performance measurably

### 8.2 Quality Metrics
- [ ] Code compiles without warnings
- [ ] No memory leaks (verified with valgrind)
- [ ] Handles edge cases gracefully
- [ ] Clear error messages for invalid SQL

### 8.3 Performance Targets
- [ ] 10,000 row table: INSERT performance acceptable
- [ ] Index scan vs table scan shows clear speedup
- [ ] Database file size is reasonable (not excessive overhead)

### 8.4 Documentation
- [ ] README with build and usage instructions
- [ ] Architecture documentation
- [ ] Code comments explain complex algorithms
- [ ] Example SQL scripts demonstrating features

---

## 9. Risks and Mitigations

### 9.1 Risk: B-tree Implementation Complexity
**Mitigation**: Start with simple fixed-order B-tree, add complexity incrementally, use existing resources and algorithms from textbooks

### 9.2 Risk: SQL Parser Complexity
**Mitigation**: Support limited SQL syntax, use recursive descent parsing, reference existing parsers for guidance

### 9.3 Risk: Time Constraints
**Mitigation**: Phased implementation allows for partial completion, core features (Phases 1-3) prioritized, JOIN and indexes can be added if time permits

### 9.4 Risk: Data Corruption
**Mitigation**: Implement careful buffer management, add integrity checks, test with various workloads

---

## 10. References and Resources

### Database Theory
- "Database System Concepts" by Silberschatz, Korth, and Sudarshan
- "Database Management Systems" by Ramakrishnan and Gehrke

### B-tree Implementation
- "Introduction to Algorithms" by CLRS (Chapter on B-trees)
- SQLite B-tree documentation

### SQL Parsing
- Recursive descent parsing tutorials
- Compiler construction resources (Dragon Book)

### SQLite Architecture
- SQLite official architecture documentation
- "Let's Build a Simple Database" tutorial series

---

## Appendix A: Example Usage

```sql
-- Create a users table
CREATE TABLE users (
    id INTEGER PRIMARY KEY,
    name TEXT,
    age INTEGER
);

-- Create an index on age
CREATE INDEX idx_age ON users(age);

-- Insert some data
INSERT INTO users VALUES (1, 'Alice', 25);
INSERT INTO users VALUES (2, 'Bob', 30);
INSERT INTO users VALUES (3, 'Charlie', 25);

-- Query with WHERE clause
SELECT * FROM users WHERE age = 25;

-- Create another table
CREATE TABLE orders (
    order_id INTEGER PRIMARY KEY,
    user_id INTEGER,
    amount INTEGER
);

-- Insert orders
INSERT INTO orders VALUES (101, 1, 50);
INSERT INTO orders VALUES (102, 2, 75);

-- JOIN query
SELECT users.name, orders.amount
FROM users
INNER JOIN orders ON users.id = orders.user_id;

-- Update data
UPDATE users SET age = 26 WHERE name = 'Alice';

-- Delete data
DELETE FROM orders WHERE amount < 60;

-- Show all tables
.tables

-- Show table schema
.schema users

-- Exit
.exit
```

---

**End of PRD**
