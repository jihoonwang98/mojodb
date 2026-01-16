# Phase 2: Basic SQL - Parser and CRUD - Task Breakdown

**Phase Goal**: Enable basic database operations through SQL with **bilingual support (English + Korean)**

**Deliverables**:
- SQL tokenizer and parser with bilingual keyword support
- CREATE TABLE, INSERT, SELECT implementation
- Simple REPL interface supporting both languages

**Success Criteria**:
- Can create tables and insert data in English SQL
- Can create tables and insert data in Korean SQL
- Can retrieve data with simple SELECT in both languages
- Can mix English and Korean SQL in same session

---

## Task Category 1: SQL Tokenizer

### Task P2.1: Token Types and Lexer Structure (Bilingual)
**Description**: Define token types and lexer structure for SQL tokenization with **bilingual keyword support (English + Korean)**.

**Test Implementation**:
- Create `tests/test_tokenizer.c`
- Test token type identification (keywords, identifiers, literals)
- Test English keywords (SELECT, INSERT, CREATE, etc.)
- Test Korean keywords (조회, 삽입, 생성, etc.)
- Test Korean particles (에서, 에, 인)
- Test edge cases (empty input, unknown characters)

**Implementation Details**:
- Create `include/tokenizer.h`
- Define TokenType enum with **60+ token types**:
  - English keywords: SELECT, INSERT, CREATE, TABLE, FROM, WHERE, VALUES, etc.
  - **Korean verbs**: 조회 (SELECT), 삽입 (INSERT), 생성 (CREATE), 삭제 (DROP)
  - **Korean particles**: 에서 (FROM), 에 (INTO), 인 (WHERE marker)
  - **Korean nouns**: 테이블 (TABLE), 컬럼 (COLUMN), 모든/전체/모두 (ALL/*)
  - **Korean types**: 정수 (INTEGER), 문자열 (TEXT)
  - **Korean constraints**: 기본/주요 (PRIMARY), 키 (KEY)
- Define Token struct (type, value, line, column)
- Define Tokenizer struct (input, position, current_char)
- **Add UTF-8 helper functions to `include/common.h`**:
  - `utf8_char_size()` - get UTF-8 character byte length
  - `utf8_is_alpha()` - check if character can start an identifier
  - `utf8_is_alnum()` - check if character can be in an identifier

**Files to Create**:
- `include/tokenizer.h`
- `tests/test_tokenizer.c`

**Files to Modify**:
- `include/common.h` (add UTF-8 helpers)

**Dependencies**: P1.2 (common.h)

**Acceptance Criteria**:
- [ ] All English SQL keywords defined as token types
- [ ] All Korean SQL keywords defined as token types
- [ ] Token struct includes position info for error reporting
- [ ] UTF-8 helper functions added to common.h
- [ ] Tests compile and structure is properly defined

**Git Tag**: `P2.1-Token-Types-and-Lexer-Structure-Bilingual`

**Complexity**: Medium

---

### Task P2.2: SQL Tokenizer Implementation (Bilingual)
**Description**: Implement the SQL tokenizer to convert SQL strings into token streams, **supporting both English and Korean keywords**.

**Test Implementation**:
- Update `tests/test_tokenizer.c`
- **English SQL tests**:
  - Test tokenizing: `CREATE TABLE test (id INTEGER);`
  - Test tokenizing: `INSERT INTO users VALUES (1, 'Alice');`
  - Test tokenizing: `SELECT * FROM users;`
- **Korean SQL tests**:
  - Test tokenizing: `users 테이블 생성 (id 정수 기본 키)`
  - Test tokenizing: `users에 (1, 'Alice') 삽입`
  - Test tokenizing: `users에서 모든 컬럼 조회`
- **Mixed SQL tests**:
  - Test tokenizing: `SELECT * FROM 사용자;` (English keywords + Korean identifier)
  - Test tokenizing: `users에서 모든 컬럼 조회` → `SELECT * FROM users;` (same AST)
- **Korean identifier tests**:
  - Test Korean table names: `사용자`, `주문`
  - Test Korean column names: `아이디`, `이름`, `나이`
- **Korean string literal tests**:
  - Test tokenizing: `INSERT INTO users VALUES (1, '홍길동');`
- Test whitespace and comment handling

**Implementation Details**:
- Create `src/tokenizer.c`
- Implement `tokenizer_init(input)` - initializes tokenizer with SQL string
- Implement `tokenizer_next_token()` - returns next token
- Implement `tokenizer_peek_token()` - peeks next token without consuming
- **Keyword matching**:
  - English keywords: case-insensitive (`strcasecmp`)
  - Korean keywords: case-sensitive (`strcmp` - no case in Korean)
  - Use KeywordMapping table with both English and Korean
- **Handle UTF-8 identifiers**:
  - Use `utf8_is_alpha()` to check identifier start
  - Use `utf8_is_alnum()` for subsequent characters
  - Advance by UTF-8 character size (1-4 bytes)
- **Handle UTF-8 string literals**:
  - Korean characters in string literals (e.g., '홍길동')
  - UTF-8 transparent byte copy
- Handle operators and punctuation (=, >, <, !=, >=, <=, (, ), ,, ;)

**Files to Create**:
- `src/tokenizer.c`
- Update `tests/test_tokenizer.c`

**Dependencies**: P2.1

**Acceptance Criteria**:
- [ ] Correctly tokenizes English CREATE TABLE statements
- [ ] Correctly tokenizes Korean CREATE TABLE statements (`테이블 생성`)
- [ ] Correctly tokenizes English INSERT statements
- [ ] Correctly tokenizes Korean INSERT statements (`삽입`)
- [ ] Correctly tokenizes English SELECT statements
- [ ] Correctly tokenizes Korean SELECT statements (`조회`)
- [ ] **Handles Korean identifiers (table/column names)**
- [ ] **Handles Korean string literals**
- [ ] **Handles mixed English-Korean SQL**
- [ ] Handles string literals with single quotes
- [ ] Handles integer literals
- [ ] Reports errors for invalid tokens
- [ ] All tests pass
- [ ] No memory leaks (valgrind clean)

**Git Tag**: `P2.2-SQL-Tokenizer-Implementation-Bilingual`

**Complexity**: Complex

---

## Task Category 2: AST and Parser Infrastructure

### Task P2.3: AST Node Structure Definition
**Description**: Define Abstract Syntax Tree (AST) node structures for SQL statements.

**Test Implementation**:
- Create `tests/test_ast.c`
- Test AST node creation and destruction
- Test memory management (no leaks)

**Implementation Details**:
- Create `include/ast.h`
- Define ASTNodeType enum (CREATE_TABLE, INSERT, SELECT, etc.)
- Define base ASTNode structure
- Define CreateTableNode (table_name, columns)
- Define ColumnDef (name, type, constraints)
- Define InsertNode (table_name, values)
- Define SelectNode (columns, table_name)
- Define utility functions for AST creation/destruction

**Files to Create**:
- `include/ast.h`
- `tests/test_ast.c`

**Dependencies**: P2.1

**Acceptance Criteria**:
- [ ] AST can represent CREATE TABLE statements
- [ ] AST can represent INSERT statements
- [ ] AST can represent SELECT statements
- [ ] Column definitions include type and constraints
- [ ] Memory properly managed (create/destroy functions)
- [ ] All tests pass

**Git Tag**: `P2.3-AST-Node-Structure-Definition`

**Complexity**: Medium

---

### Task P2.4: Parser Infrastructure (Bilingual)
**Description**: Create the parser framework with **language detection and bilingual routing**.

**Test Implementation**:
- Create `tests/test_parser.c`
- Test parser initialization
- **Test language detection**:
  - English SQL starts with verb (SELECT, INSERT, CREATE) → English parser
  - Korean SQL starts with identifier (table name) → Korean parser
- Test token consumption and expectation
- Test error recovery and reporting

**Implementation Details**:
- Create `include/parser.h`
- Create `src/parser.c`
- Implement Parser struct (tokenizer, current_token, errors)
- Implement `parser_init(sql_input)` - initializes parser
- **Implement `parser_parse()` - detects language and routes to appropriate parser**:
  ```c
  ASTNode* parser_parse(Parser* p) {
      Token* first = p->current_token;

      // Language detection
      if (first->type == TOKEN_SELECT || first->type == TOKEN_INSERT ||
          first->type == TOKEN_CREATE || first->type == TOKEN_DROP) {
          // English SQL: starts with verb
          return parse_english_statement(p);
      } else if (first->type == TOKEN_IDENTIFIER) {
          // Korean SQL: starts with table name
          return parse_korean_statement(p);
      } else {
          parser_error(p, "Unknown statement type");
          return NULL;
      }
  }
  ```
- Implement `parser_advance()` - consumes current token
- Implement `parser_expect(token_type)` - expects specific token or error
- Implement `parser_error(message)` - error reporting
- Implement `parser_free()` - cleanup
- **Forward declare parse_english_statement() and parse_korean_statement()**

**Files to Create**:
- `include/parser.h`
- `src/parser.c`
- `tests/test_parser.c`

**Dependencies**: P2.2, P2.3

**Acceptance Criteria**:
- [ ] Parser can initialize with SQL input
- [ ] **Language detection works correctly**
- [ ] **English SQL routes to English parser**
- [ ] **Korean SQL routes to Korean parser**
- [ ] Token consumption works correctly
- [ ] Error messages include line/column info
- [ ] Parser cleans up resources properly
- [ ] All tests pass

**Git Tag**: `P2.4-Parser-Infrastructure-Bilingual`

**Complexity**: Medium

---

### Task P2.5: CREATE TABLE Parser (English + Korean)
**Description**: Implement parsing for CREATE TABLE statements in **both English and Korean**.

**Test Implementation**:
- Update `tests/test_parser.c`
- **English CREATE TABLE tests**:
  - Test parsing: `CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);`
  - Test parsing with multiple columns
  - Test parsing without PRIMARY KEY
- **Korean CREATE TABLE tests**:
  - Test parsing: `users 테이블 생성 (id 정수 기본 키, name 문자열)`
  - Test parsing: `주문 테이블 생성 (order_id 정수, amount 정수)`
  - Test Korean type keywords: `정수` (INTEGER), `문자열` (TEXT)
  - Test Korean constraint: `기본 키`, `주요 키` (PRIMARY KEY)
- Test error handling for malformed CREATE TABLE

**Implementation Details**:
- Create `src/parser_english.c`:
  - Implement `parse_english_create_table()` - parses English CREATE TABLE
  - Pattern: `CREATE TABLE <name> (<columns>)`
- Create `src/parser_korean.c`:
  - Implement `parse_korean_create_table()` - parses Korean CREATE TABLE
  - Pattern: `<name> 테이블 생성 (<columns>)`
- **Both parsers generate the same AST (CreateTableNode)**
- Parse table name
- Parse column definitions (name, type, constraints)
- Handle PRIMARY KEY constraint (both `PRIMARY KEY` and `기본 키`)
- Support both English types (INTEGER, TEXT) and Korean types (정수, 문자열)
- Return CreateTableNode AST

**Files to Create**:
- `src/parser_english.c`
- `src/parser_korean.c`
- Update `tests/test_parser.c`

**Dependencies**: P2.4

**Acceptance Criteria**:
- [ ] Parses English CREATE TABLE correctly
- [ ] **Parses Korean CREATE TABLE correctly (`테이블 생성`)**
- [ ] **Both generate identical AST**
- [ ] Handles PRIMARY KEY constraint (English and Korean)
- [ ] Supports multiple columns
- [ ] **Supports Korean type keywords (정수, 문자열)**
- [ ] Proper error for missing table name
- [ ] Proper error for missing column definitions
- [ ] All tests pass

**Git Tag**: `P2.5-CREATE-TABLE-Parser-Bilingual`

**Complexity**: Complex

---

### Task P2.6: INSERT Parser (English + Korean)
**Description**: Implement parsing for INSERT statements in **both English and Korean**.

**Test Implementation**:
- Update `tests/test_parser.c`
- **English INSERT tests**:
  - Test parsing: `INSERT INTO users VALUES (1, 'Alice');`
  - Test parsing: `INSERT INTO users (id, name) VALUES (1, 'Alice');`
- **Korean INSERT tests**:
  - Test parsing: `users에 (1, 'Alice') 삽입`
  - Test parsing: `주문에 (101, 50) 삽입`
  - Test Korean string literals: `users에 (1, '홍길동') 삽입`
- Test error handling for malformed INSERT

**Implementation Details**:
- Update `src/parser_english.c`:
  - Implement `parse_english_insert()` - parses English INSERT
  - Pattern: `INSERT INTO <table> VALUES (<values>)`
- Update `src/parser_korean.c`:
  - Implement `parse_korean_insert()` - parses Korean INSERT
  - Pattern: `<table>에 (<values>) 삽입`
- **Both parsers generate the same AST (InsertNode)**
- Parse table name
- Parse VALUES clause
- Handle integer and string literals (including Korean text)
- Return InsertNode AST

**Files to Create**:
- Update `src/parser_english.c`
- Update `src/parser_korean.c`
- Update `tests/test_parser.c`

**Dependencies**: P2.4

**Acceptance Criteria**:
- [ ] Parses English INSERT correctly
- [ ] **Parses Korean INSERT correctly (`삽입`)**
- [ ] **Both generate identical AST**
- [ ] Handles integer literals
- [ ] Handles string literals (with single quotes)
- [ ] **Handles Korean string literals (e.g., '홍길동')**
- [ ] Proper error for missing VALUES
- [ ] All tests pass

**Git Tag**: `P2.6-INSERT-Parser-Bilingual`

**Complexity**: Medium

---

### Task P2.7: SELECT Parser (English + Korean)
**Description**: Implement parsing for basic SELECT statements in **both English and Korean**.

**Test Implementation**:
- Update `tests/test_parser.c`
- **English SELECT tests**:
  - Test parsing: `SELECT * FROM users;`
  - Test parsing: `SELECT id, name FROM users;`
- **Korean SELECT tests**:
  - Test parsing: `users에서 모든 컬럼 조회`
  - Test parsing: `users에서 id, name 조회`
  - Test parsing: `users에서 * 조회` (asterisk alternative)
  - Test Korean column keywords: `모든 컬럼`, `전체`, `모두`
- **Mixed tests**:
  - Test parsing: `SELECT * FROM 사용자;` (English + Korean identifier)
- Test error handling for malformed SELECT

**Implementation Details**:
- Update `src/parser_english.c`:
  - Implement `parse_english_select()` - parses English SELECT
  - Pattern: `SELECT <columns> FROM <table>`
- Update `src/parser_korean.c`:
  - Implement `parse_korean_select()` - parses Korean SELECT
  - Pattern: `<table>에서 <columns> 조회`
  - Handle `모든 컬럼`, `전체`, `모두`, `*` as wildcard
- **Both parsers generate the same AST (SelectNode)**
- Parse column list (wildcard `*` or specific columns)
- Parse table name
- Return SelectNode AST

**Files to Create**:
- Update `src/parser_english.c`
- Update `src/parser_korean.c`
- Update `tests/test_parser.c`

**Dependencies**: P2.4

**Acceptance Criteria**:
- [ ] Parses English SELECT * correctly
- [ ] Parses English specific column selection correctly
- [ ] **Parses Korean SELECT correctly (`조회`)**
- [ ] **Parses Korean wildcard (`모든 컬럼`, `전체`, `모두`)**
- [ ] **Both generate identical AST**
- [ ] Handles FROM clause / `에서` particle
- [ ] **Mixed English-Korean SQL works**
- [ ] Proper error for missing FROM/에서
- [ ] Proper error for missing table name
- [ ] All tests pass

**Git Tag**: `P2.7-SELECT-Parser-Bilingual`

**Complexity**: Complex

---

## Task Category 3: UPDATE/DELETE Statements

### Task P2.8-P2.9: UPDATE and DELETE Parser (Bilingual)
**Description**: Implement parsing for UPDATE and DELETE statements in **both English and Korean**, with WHERE clause support.

**Test Implementation**:
- Update `tests/test_parser.c`
- **English UPDATE tests**:
  - Test parsing: `UPDATE users SET name = 'Bob' WHERE id = 1;`
  - Test parsing without WHERE clause
- **Korean UPDATE tests**:
  - Test parsing: `users에서 id가 1인 것의 name을 'Bob'으로 수정`
  - Test parsing: `users에서 id가 1인 컬럼의 name을 'Alice'로 수정`
  - Test parsing without "것"/"컬럼" marker
- **English DELETE tests**:
  - Test parsing: `DELETE FROM users WHERE id = 1;`
  - Test parsing without WHERE clause
- **Korean DELETE tests**:
  - Test parsing: `users에서 id가 1인 것 삭제`
  - Test parsing: `users에서 id가 1인 컬럼 삭제`
  - Test parsing without marker
- Test WHERE clause with comparison operators (=, >, <, !=, >=, <=)
- Test error handling for malformed statements

**Implementation Details**:
- Add new tokens to `include/tokenizer.h`:
  - Korean particles: TOKEN_것, TOKEN_의, TOKEN_을, TOKEN_를, TOKEN_로, TOKEN_으로, TOKEN_가
- Update `src/tokenizer.c`:
  - Add Korean particle mappings
  - Improve parse_identifier to handle "으로" correctly
- Extend `include/ast.h`:
  - Define UpdateNode (table_name, column_name, new_value, where)
  - Define DeleteNode (table_name, where)
  - Define WhereClause (column_name, operator, value)
- Update `src/parser_english.c`:
  - Implement `parse_english_where_clause()` - parses WHERE conditions
  - Implement `parse_english_update()` - parses UPDATE statements
  - Implement `parse_english_delete()` - parses DELETE statements
- Update `src/parser_korean.c`:
  - Implement `parse_korean_where_condition()` - parses Korean WHERE (column가 value인)
  - Implement `parse_korean_update()` - parses Korean UPDATE
  - Implement `parse_korean_delete()` - parses Korean DELETE
  - Implement statement type detection (lookahead for 조회/수정/삭제)
- **Both parsers generate the same AST**
- Support optional "것" and "컬럼" markers in Korean (equal priority)

**Files to Modify**:
- `include/tokenizer.h`
- `src/tokenizer.c`
- `include/ast.h`
- `src/ast.c`
- `src/parser_english.c`
- `src/parser_korean.c`
- `tests/test_parser.c`

**Dependencies**: P2.7

**Acceptance Criteria**:
- [ ] Parses English UPDATE/DELETE correctly
- [ ] **Parses Korean UPDATE/DELETE correctly**
- [ ] **Both generate identical AST**
- [ ] WHERE clause parsing works (English: all operators, Korean: EQUALS)
- [ ] **"것" and "컬럼" both supported in Korean**
- [ ] **TOKEN_으로 added for Korean particle variant**
- [ ] Handles statements without WHERE clause
- [ ] All tests pass (48/48)
- [ ] No memory leaks (valgrind clean)

**Git Tag**: `P2.8-P2.9-UPDATE-DELETE-Bilingual`

**Complexity**: Complex

**Status**: ✅ **COMPLETED** (2026-01-12)

---

## Task Category 4: Table Management

### Task P2.10: Table Schema Structure
**Description**: Define data structures for table schema management.

**Test Implementation**:
- Create `tests/test_schema.c`
- Test schema creation and destruction
- Test column lookup by name
- Test schema validation

**Implementation Details**:
- Create `include/schema.h`
- Define Column struct (name, type, is_primary_key, offset)
- Define TableSchema struct (table_name, columns, column_count, row_size)
- Implement `schema_create(name, columns, count)` - creates schema
- Implement `schema_find_column(schema, name)` - finds column by name
- Implement `schema_free(schema)` - frees schema memory
- Calculate row size based on column types

**Files to Create**:
- `include/schema.h`
- `src/schema.c`
- `tests/test_schema.c`

**Dependencies**: P2.3

**Acceptance Criteria**:
- [ ] Schema stores column definitions
- [ ] Row size correctly calculated
- [ ] Column lookup by name works
- [ ] PRIMARY KEY tracked
- [ ] Memory properly managed
- [ ] All tests pass

**Git Tag**: `P2.10-Table-Schema-Structure`

**Complexity**: Medium

---

### Task P2.11: Table Catalog and Metadata Storage
**Description**: Implement table catalog for storing and retrieving table metadata.

**Test Implementation**:
- Create `tests/test_catalog.c`
- Test table creation in catalog
- Test table lookup by name
- Test catalog persistence
- Test duplicate table name handling

**Implementation Details**:
- Create `include/catalog.h`
- Create `src/catalog.c`
- Define Catalog struct (tables array, count)
- Implement `catalog_init(pager)` - initializes catalog from metadata
- Implement `catalog_create_table(catalog, schema)` - adds table to catalog
- Implement `catalog_find_table(catalog, name)` - finds table by name
- Implement `catalog_drop_table(catalog, name)` - removes table
- Store catalog metadata in database file (special pages)
- Serialize/deserialize table schemas

**Files to Create**:
- `include/catalog.h`
- `src/catalog.c`
- `tests/test_catalog.c`

**Dependencies**: P2.8, P1.9 (pager with buffer pool)

**Acceptance Criteria**:
- [ ] Can create tables and store in catalog
- [ ] Can find tables by name
- [ ] Catalog persists across restarts
- [ ] Duplicate table names rejected
- [ ] All tests pass

**Git Tag**: `P2.11-Table-Catalog-and-Metadata-Storage`

**Complexity**: Complex

---

### Task P2.12: Row Serialization
**Description**: Implement row serialization and deserialization for table data.

**Test Implementation**:
- Create `tests/test_row.c`
- Test row serialization with INTEGER columns
- Test row serialization with TEXT columns
- Test row deserialization
- Test mixed column types

**Implementation Details**:
- Create `include/row.h`
- Create `src/row.c`
- Define Row struct (values array based on schema)
- Define Value union (integer, text pointer)
- Implement `row_serialize(row, schema, buffer)` - serializes row to bytes
- Implement `row_deserialize(buffer, schema)` - deserializes bytes to row
- Handle INTEGER (8 bytes fixed)
- Handle TEXT (length prefix + data, max 4KB)
- Implement `row_free(row)` - frees row memory

**Files to Create**:
- `include/row.h`
- `src/row.c`
- `tests/test_row.c`

**Dependencies**: P2.8

**Acceptance Criteria**:
- [ ] INTEGER values serialized as 8 bytes
- [ ] TEXT values serialized with length prefix
- [ ] Round-trip serialization preserves data
- [ ] Memory properly managed
- [ ] All tests pass

**Git Tag**: `P2.12-Row-Serialization`

**Complexity**: Medium

---

## Task Category 4: Query Executor

### Task P2.13: Query Executor Infrastructure
**Description**: Create the query executor framework.

**Test Implementation**:
- Create `tests/test_executor.c`
- Test executor initialization
- Test result set structure
- Test executor cleanup

**Implementation Details**:
- Create `include/executor.h`
- Create `src/executor.c`
- Define ExecuteResult struct (status, message, result_set)
- Define ResultSet struct (rows, column_names, row_count)
- Implement `executor_init(catalog)` - initializes executor
- Implement `executor_execute(executor, ast)` - executes AST and returns result
- Implement `executor_free_result(result)` - frees result memory
- Dispatch to specific executors based on AST type

**Files to Create**:
- `include/executor.h`
- `src/executor.c`
- `tests/test_executor.c`

**Dependencies**: P2.9, P2.10

**Acceptance Criteria**:
- [ ] Executor initializes with catalog
- [ ] Result structure captures execution outcome
- [ ] Proper dispatch to statement-specific executors
- [ ] Memory properly managed
- [ ] All tests pass

**Git Tag**: `P2.13-Query-Executor-Infrastructure`

**Complexity**: Medium

---

### Task P2.14: CREATE TABLE Executor
**Description**: Implement execution of CREATE TABLE statements.

**Test Implementation**:
- Update `tests/test_executor.c`
- Test creating a simple table
- Test creating table with multiple columns
- Test error on duplicate table name
- Test error on invalid column types

**Implementation Details**:
- Implement `execute_create_table(executor, node)` - executes CREATE TABLE
- Create TableSchema from CreateTableNode
- Allocate B-tree for table data
- Add table to catalog
- Return success/error result

**Files to Create**:
- Update `src/executor.c`
- Update `tests/test_executor.c`

**Dependencies**: P2.11

**Acceptance Criteria**:
- [ ] Creates table successfully
- [ ] Schema stored in catalog
- [ ] B-tree allocated for table
- [ ] Proper error for duplicate names
- [ ] All tests pass

**Git Tag**: `P2.14-CREATE-TABLE-Executor`

**Complexity**: Medium

---

### Task P2.15: INSERT Executor
**Description**: Implement execution of INSERT statements.

**Test Implementation**:
- Update `tests/test_executor.c`
- Test inserting a row with all columns
- Test inserting with partial columns
- Test error on table not found
- Test error on type mismatch
- Test PRIMARY KEY uniqueness enforcement

**Implementation Details**:
- Implement `execute_insert(executor, node)` - executes INSERT
- Look up table in catalog
- Validate column names if specified
- Create Row from values
- Serialize row and insert into table's B-tree
- Use PRIMARY KEY value as B-tree key
- Return success/error result with row count

**Files to Create**:
- Update `src/executor.c`
- Update `tests/test_executor.c`

**Dependencies**: P2.12

**Acceptance Criteria**:
- [ ] Inserts row with correct values
- [ ] Validates table exists
- [ ] Validates column names
- [ ] Enforces PRIMARY KEY uniqueness
- [ ] Returns row count on success
- [ ] All tests pass

**Git Tag**: `P2.15-INSERT-Executor`

**Complexity**: Medium

---

### Task P2.16: SELECT Executor
**Description**: Implement execution of basic SELECT statements.

**Test Implementation**:
- Update `tests/test_executor.c`
- Test SELECT * FROM table
- Test SELECT specific columns
- Test SELECT from empty table
- Test error on table not found
- Test error on invalid column name

**Implementation Details**:
- Implement `execute_select(executor, node)` - executes SELECT
- Look up table in catalog
- Validate column names
- Use B-tree cursor to scan table
- Deserialize rows and project requested columns
- Build ResultSet with rows
- Return result with row count

**Files to Create**:
- Update `src/executor.c`
- Update `tests/test_executor.c`

**Dependencies**: P2.13, P1.16 (cursor)

**Acceptance Criteria**:
- [ ] SELECT * returns all columns
- [ ] Column selection works correctly
- [ ] Handles empty table gracefully
- [ ] Validates table and column names
- [ ] Returns rows in correct order
- [ ] All tests pass

**Git Tag**: `P2.16-SELECT-Executor`

**Complexity**: Medium

---

### Task P2.17: UPDATE Executor
**Description**: Implement execution of UPDATE statements with WHERE clause support.

**Test Implementation**:
- Update `tests/test_executor.c`
- Test UPDATE with WHERE clause
- Test UPDATE without WHERE clause (update all rows)
- Test UPDATE with no matching rows
- Test error on table not found
- Test error on invalid column name
- Test PRIMARY KEY update validation

**Implementation Details**:
- Implement `execute_update(executor, node)` - executes UPDATE
- Look up table in catalog
- Validate column name exists
- Use B-tree cursor to scan table
- For each row:
  - Deserialize row
  - Evaluate WHERE condition (if present)
  - If matches: update column value and serialize back
  - Write updated row to B-tree
- Return result with updated row count
- Handle PRIMARY KEY updates (if updating key column, validate uniqueness)

**Files to Create**:
- Update `src/executor.c`
- Update `tests/test_executor.c`

**Dependencies**: P2.16, P2.8-P2.9 (UPDATE AST)

**Acceptance Criteria**:
- [ ] UPDATE with WHERE updates only matching rows
- [ ] UPDATE without WHERE updates all rows
- [ ] Returns correct updated row count
- [ ] Validates table and column names
- [ ] PRIMARY KEY uniqueness enforced on updates
- [ ] All tests pass

**Git Tag**: `P2.17-UPDATE-Executor`

**Complexity**: Medium

---

### Task P2.18: DELETE Executor
**Description**: Implement execution of DELETE statements with WHERE clause support.

**Test Implementation**:
- Update `tests/test_executor.c`
- Test DELETE with WHERE clause
- Test DELETE without WHERE clause (delete all rows)
- Test DELETE with no matching rows
- Test error on table not found
- Test DELETE preserves other rows

**Implementation Details**:
- Implement `execute_delete(executor, node)` - executes DELETE
- Look up table in catalog
- Use B-tree cursor to scan table
- Collect keys of rows to delete:
  - Deserialize row
  - Evaluate WHERE condition (if present)
  - If matches: collect PRIMARY KEY value
- Delete rows by key from B-tree (btree_delete)
- Return result with deleted row count
- Note: Scan first, then delete to avoid cursor invalidation

**Files to Create**:
- Update `src/executor.c`
- Update `tests/test_executor.c`

**Dependencies**: P2.16, P2.8-P2.9 (DELETE AST)

**Acceptance Criteria**:
- [ ] DELETE with WHERE deletes only matching rows
- [ ] DELETE without WHERE deletes all rows
- [ ] Returns correct deleted row count
- [ ] Validates table name
- [ ] Other rows remain intact
- [ ] All tests pass

**Git Tag**: `P2.18-DELETE-Executor`

**Complexity**: Medium

---

## Task Category 5: REPL Interface

### Task P2.19: Basic REPL Loop
**Description**: Implement the Read-Eval-Print Loop for interactive SQL execution.

**Test Implementation**:
- Create `tests/test_repl.c`
- Test input parsing
- Test multi-line statement handling
- Test statement completion detection (semicolon)

**Implementation Details**:
- Create `include/repl.h`
- Create `src/repl.c`
- Implement `repl_init(db_filename)` - initializes REPL with database
- Implement `repl_run()` - main REPL loop
- Implement `repl_execute(sql)` - executes single SQL statement
- Read input line by line
- Detect statement end (semicolon)
- Handle multi-line input
- Print results or errors

**Files to Create**:
- `include/repl.h`
- `src/repl.c`
- `tests/test_repl.c`

**Dependencies**: P2.14, P2.17-P2.18 (UPDATE/DELETE executors)

**Acceptance Criteria**:
- [ ] REPL starts and accepts input
- [ ] Single-line statements execute
- [ ] Multi-line statements supported
- [ ] Errors displayed clearly
- [ ] All tests pass

**Git Tag**: `P2.19-Basic-REPL-Loop`

**Complexity**: Medium

---

### Task P2.20: Result Formatting
**Description**: Implement formatted output for query results.

**Test Implementation**:
- Update `tests/test_repl.c`
- Test table formatting with headers
- Test column width calculation
- Test empty result handling

**Implementation Details**:
- Update `src/repl.c`
- Implement `format_result(result_set)` - formats result as table
- Calculate column widths based on content
- Print header row with column names
- Print separator line
- Print data rows
- Print row count summary

**Files to Create**:
- Update `src/repl.c`
- Update `tests/test_repl.c`

**Dependencies**: P2.15

**Acceptance Criteria**:
- [ ] Results displayed in table format
- [ ] Column headers shown
- [ ] Columns properly aligned
- [ ] Row count displayed
- [ ] Empty result handled gracefully
- [ ] All tests pass

**Git Tag**: `P2.20-Result-Formatting`

**Complexity**: Simple

---

### Task P2.21: Meta Commands
**Description**: Implement meta commands for REPL (.tables, .schema, .exit).

**Test Implementation**:
- Update `tests/test_repl.c`
- Test .tables command
- Test .schema command
- Test .exit command
- Test unknown meta command handling

**Implementation Details**:
- Update `src/repl.c`
- Implement `.tables` - lists all tables in database
- Implement `.schema [table]` - shows table schema (or all schemas)
- Implement `.exit` - exits REPL gracefully
- Implement `.help` - shows available commands
- Meta commands start with `.` and don't require semicolon

**Files to Create**:
- Update `src/repl.c`
- Update `tests/test_repl.c`

**Dependencies**: P2.18

**Acceptance Criteria**:
- [ ] .tables lists all tables
- [ ] .schema shows table structure
- [ ] .exit closes cleanly
- [ ] .help shows commands
- [ ] Unknown commands show error
- [ ] All tests pass

**Git Tag**: `P2.21-Meta-Commands`

**Complexity**: Simple

---

## Task Category 6: Integration and Documentation

### Task P2.22: End-to-End Integration Tests
**Description**: Create comprehensive integration tests for Phase 2 functionality.

**Test Implementation**:
- Create `tests/test_phase2_integration.c`
- Test complete workflow: CREATE TABLE → INSERT → SELECT
- Test multiple tables
- Test data persistence across restarts
- Test error scenarios

**Implementation Details**:
- Test full SQL workflow
- Verify data integrity
- Test with various data types
- Test edge cases (empty tables, long text values)
- Measure basic performance

**Files to Create**:
- `tests/test_phase2_integration.c`

**Dependencies**: P2.19

**Acceptance Criteria**:
- [ ] Complete CRUD workflow works
- [ ] Data persists correctly
- [ ] No memory leaks (valgrind clean)
- [ ] All edge cases handled
- [ ] All tests pass

**Git Tag**: `P2.22-End-to-End-Integration-Tests`

**Complexity**: Complex

---

### Task P2.23: Phase 2 Demo Program
**Description**: Create a demo program showcasing Phase 2 functionality.

**Test Implementation**:
- N/A (demo program)

**Implementation Details**:
- Create `src/demo_phase2.c`
- Demonstrate CREATE TABLE with various columns
- Demonstrate INSERT with different data types
- Demonstrate SELECT * and specific columns
- Show REPL usage
- Show meta commands usage

**Files to Create**:
- `src/demo_phase2.c`

**Dependencies**: P2.22

**Acceptance Criteria**:
- [ ] Demo compiles and runs
- [ ] Shows all Phase 2 features
- [ ] Output is clear and informative
- [ ] No errors or warnings

**Git Tag**: `P2.23-Phase-2-Demo-Program`

**Complexity**: Simple

---

### Task P2.24: Phase 2 Documentation
**Description**: Document all Phase 2 implementations in the docs folder.

**Test Implementation**:
- N/A (documentation)

**Implementation Details**:
- Create documentation for each task in `docs/phase2/` folder
- Document tokenizer design and implementation
- Document parser architecture (recursive descent)
- Document AST structure
- Document schema and catalog design
- Document executor architecture
- Document REPL implementation
- Include code examples and diagrams where helpful

**Files to Create**:
- `docs/phase2/P2.1.md` through `docs/phase2/P2.23.md`

**Dependencies**: P2.23

**Acceptance Criteria**:
- [ ] All tasks documented in Korean
- [ ] Clear explanations of design decisions
- [ ] Code examples included
- [ ] Implementation details described

**Git Tag**: `P2.24-Phase-2-Documentation`

**Complexity**: Medium

---

## Task Summary

### Total Tasks: 24

**By Complexity**:
- Simple: 4 tasks
- Medium: 16 tasks
- Complex: 4 tasks

**By Category**:
- SQL Tokenizer: 2 tasks (P2.1 - P2.2)
- AST and Parser: 5 tasks (P2.3 - P2.7)
- UPDATE/DELETE Statements: 1 task (P2.8-P2.9) ✅ **COMPLETED**
- Table Management: 3 tasks (P2.10 - P2.12) ✅ **COMPLETED**
- Query Executor: 6 tasks (P2.13 - P2.18)
- REPL Interface: 3 tasks (P2.19 - P2.21)
- Integration & Docs: 3 tasks (P2.22 - P2.24)

---

## Recommended Implementation Order

1. **Tokenizer** (P2.1 → P2.2): Build lexical analysis ✅
2. **Parser Foundation** (P2.3 → P2.4): AST and parser infrastructure ✅
3. **Statement Parsers** (P2.5 → P2.7): Parse CREATE, INSERT, SELECT ✅
4. **UPDATE/DELETE Parser** (P2.8-P2.9): Parse UPDATE, DELETE with WHERE ✅
5. **Table Layer** (P2.10 → P2.12): Schema, catalog, row handling ✅
6. **Executor** (P2.13 → P2.18): Execute CREATE, INSERT, SELECT, UPDATE, DELETE
7. **REPL** (P2.19 → P2.21): User interface
8. **Integration** (P2.22 → P2.24): Testing and documentation

---

## Phase 2 Completion Checklist

When all tasks are complete, verify:
- [ ] Can parse CREATE TABLE, INSERT, SELECT, UPDATE, DELETE statements
- [ ] Can create tables with INTEGER and TEXT columns
- [ ] Can insert data into tables
- [ ] Can retrieve data with SELECT
- [ ] Can update data with UPDATE (with/without WHERE)
- [ ] Can delete data with DELETE (with/without WHERE)
- [ ] REPL accepts and executes SQL
- [ ] Meta commands (.tables, .schema, .exit) work
- [ ] Data persists across restarts
- [ ] No memory leaks (valgrind clean)
- [ ] All unit and integration tests pass
- [ ] Code compiles without warnings
- [ ] Documentation complete in docs/phase2/

**Phase 2 is complete when the above checklist is satisfied!**

---

## Next Steps After Phase 2

After completing Phase 2, you'll be ready for:
- **Phase 3**: Advanced query features and optimizations
- Complex WHERE clause support (multiple conditions, AND/OR logic)
- Comparison operators beyond EQUALS (!=, <, >, <=, >=)
- Query optimization (index usage, query planning)
- JOIN operations (INNER JOIN, LEFT JOIN)
- Aggregation functions (COUNT, SUM, AVG, MIN, MAX)
- GROUP BY and HAVING clauses

The SQL parser and executor built in Phase 2 provide the foundation for these advanced features!
