# Phase 4: Relational Queries with JOIN - Task Breakdown

**Phase Goal**: 다중 테이블 쿼리 지원으로 관계형 데이터베이스의 핵심 기능 구현

---

## 📝 Task Overview

**Deliverables**:
- INNER JOIN 파싱 (영어 및 한국어)
- 중첩 루프 조인 알고리즘 (Nested Loop Join)
- 다중 테이블 쿼리 실행
- JOIN 조건 평가 (ON 절)
- 성능 벤치마크 (Phase 5 INDEX 비교를 위한 baseline)

**Success Criteria**:
- ✅ 두 테이블 INNER JOIN 가능
- ✅ 결과가 JOIN 조건과 올바르게 일치
- ✅ WHERE 절과 JOIN 동시 사용 가능
- ✅ 10,000 x 10,000 rows JOIN 실행 가능 (성능 baseline 기록)
- ✅ 영어/한국어 SQL 모두 지원
- ✅ 모든 테스트 통과 (목표: 80+ tests)

**Current Status**: Not started (0/12 tasks)

---

## Task Category 1: JOIN Parsing

### Task P4.1: JOIN Keyword Tokenization
**Description**: Tokenizer에 JOIN 관련 키워드 추가

**Test Implementation**:
- Update `tests/test_tokenizer.c`
- Test English JOIN token recognition: JOIN, INNER, ON
- Test Korean JOIN keywords: "결합", "내부결합", "하여"

**Implementation Details**:
- Update `include/tokenizer.h`
- Add JOIN-related token types:
  - `TOKEN_JOIN` (English: JOIN keyword - used in both English and Korean SQL)
  - `TOKEN_INNER` (English: INNER keyword - used in both English and Korean SQL)
  - `TOKEN_ON` (English: ON keyword - used in English SQL only)
  - `TOKEN_결합` (Korean: "결합" - combine/join verb, generic join for all types)
  - `TOKEN_내부결합` (Korean: "내부결합" - inner join, explicit INNER variant)
  - `TOKEN_하여` (Korean: "하여" - connective ending, completes join verb)
- Update `src/tokenizer.c`
- Add keyword mappings for new tokens:
  ```c
  // English JOIN keywords (used in both English and Korean SQL)
  {"INNER",      TOKEN_INNER},
  {"JOIN",       TOKEN_JOIN},
  {"ON",         TOKEN_ON},

  // Korean JOIN keywords (used in Korean SQL only)
  {"결합",       TOKEN_결합},
  {"내부결합",   TOKEN_내부결합},
  {"하여",       TOKEN_하여},
  ```
- **Note**: Korean SQL supports 4 variants:
  1. `로 결합하여` (pure Korean, concise - recommended)
  2. `로 내부결합하여` (pure Korean, explicit INNER)
  3. `로 INNER JOIN하여` (English keywords, Korean structure)
  4. `로 JOIN하여` (English concise, Korean structure)
- Test all new tokens

**Files to Create**:
- Update `include/tokenizer.h`
- Update `src/tokenizer.c`
- Update `tests/test_tokenizer.c`

**Dependencies**: P3.1 (WHERE Keyword Tokenization)

**Acceptance Criteria**:
- [ ] English keywords tokenized: JOIN, INNER, ON
- [ ] Korean keywords tokenized: "결합", "내부결합", "하여"
- [ ] English INNER and JOIN keywords can be used in Korean SQL context
- [ ] All 4 Korean JOIN variants supported (결합하여/내부결합하여/INNER JOIN하여/JOIN하여)
- [ ] All tests pass

**Git Tag**: `P4.1-JOIN-Keyword-Tokenization`

**Complexity**: Easy

---

### Task P4.2: AST Nodes for JOIN Clause
**Description**: JOIN 절 표현을 위한 AST 노드 추가

**Test Implementation**:
- Update `tests/test_ast.c`
- Test JOIN clause AST node creation
- Test ON condition node creation
- Test multi-table reference nodes
- Test AST node memory management

**Implementation Details**:
- Update `include/ast.h`
- Define new AST node types:
  ```c
  typedef enum {
      // ... existing types ...
      AST_JOIN_CLAUSE,
      AST_JOIN_CONDITION
  } ASTNodeType;
  ```
- Define JOIN clause structure:
  ```c
  struct {
      char* left_table;           // Left table name
      char* right_table;          // Right table name
      JoinType join_type;         // INNER (extensible to LEFT, RIGHT)
      struct ASTNode* on_condition;  // ON clause (condition)
  } join_clause;
  ```
- Update `src/ast.c`
- Implement AST node creation functions:
  - `ast_create_join_clause()`
  - `ast_create_join_condition()`
- Implement AST node destruction (handle recursive cleanup)
- Integrate with SELECT AST node:
  ```c
  struct {
      char** columns;
      int column_count;
      char* table_name;              // Primary table
      ASTNode* where_clause;
      ASTNode* join_clause;          // NEW: JOIN clause
  } select;
  ```

**Files to Create**:
- Update `include/ast.h`
- Update `src/ast.c`
- Update `tests/test_ast.c`

**Dependencies**: P3.2 (WHERE AST Nodes)

**Acceptance Criteria**:
- [ ] JOIN clause AST nodes defined
- [ ] ON condition nodes support comparison operators
- [ ] Multi-table references handled
- [ ] AST creation functions work correctly
- [ ] Memory properly managed (no leaks)
- [ ] All tests pass

**Git Tag**: `P4.2-JOIN-AST-Nodes`

**Complexity**: Easy

---

### Task P4.3: Parser - JOIN Clause (English)
**Description**: JOIN 절 파싱 로직 (영어 SQL)

**Test Implementation**:
- Update `tests/test_parser.c`
- Test parsing: `SELECT * FROM users INNER JOIN orders ON users.id = orders.user_id`
- Test parsing: `SELECT users.name, orders.amount FROM users JOIN orders ON users.id = orders.user_id`
- Test parsing with WHERE: `SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 20`
- Test error handling for malformed JOIN clauses

**Implementation Details**:
- Update `src/parser_english.c`
- Implement `parse_english_join_clause()`:
  - Entry point for JOIN parsing
  - Expects INNER JOIN or JOIN keyword
  - Parses: `INNER JOIN <table> ON <condition>`
  - Pattern: `FROM <table1> INNER JOIN <table2> ON <table1.col> = <table2.col>`
- Implement `parse_join_condition()`:
  - Similar to WHERE condition parsing
  - Support table-qualified column names: `table.column`
  - Operators: =, !=, <, >, <=, >=
- Update `parse_english_select()`:
  - After parsing FROM clause, check for JOIN keyword
  - Parse optional JOIN clause
  - Parse optional WHERE clause (after JOIN)
- Error handling:
  - Missing ON clause
  - Invalid table names
  - Missing join condition

**Files to Create**:
- Update `src/parser_english.c`
- Update `tests/test_parser.c`

**Dependencies**: P4.2, P3.3 (WHERE Parser English)

**Acceptance Criteria**:
- [ ] Parses INNER JOIN correctly
- [ ] Parses ON condition with table-qualified columns
- [ ] Handles JOIN + WHERE combinations
- [ ] Column projection works with JOIN
- [ ] Proper error messages for malformed JOIN
- [ ] All tests pass

**Git Tag**: `P4.3-JOIN-Parser-English`

**Complexity**: Medium

---

### Task P4.4: Parser - JOIN Clause (Korean)
**Description**: JOIN 절 파싱 로직 (한국어 SQL)

**Test Implementation**:
- Update `tests/test_parser.c`
- Test parsing (2-table, variant 1): `users와 orders를 users.id = orders.user_id로 결합하여 모든 컬럼 조회`
- Test parsing (2-table, variant 2): `users와 orders를 users.id = orders.user_id로 내부결합하여 조회`
- Test parsing (2-table, variant 3): `users와 orders를 users.id = orders.user_id로 INNER JOIN하여 조회`
- Test parsing (2-table, variant 4): `users와 orders를 users.id = orders.user_id로 JOIN하여 조회`
- Test parsing (2-table + WHERE): `users와 orders를 users.id = orders.user_id로 결합하여 users.age > 20인 모든 컬럼 조회`
- Test parsing (3-table): `users와 orders를 users.id = orders.user_id로 결합하여 products를 orders.product_id = products.id로 결합하여 모든 컬럼 조회`
- Test parsing (3-table + WHERE + mixed variants): `users와 orders를 X로 내부결합하여 products를 Y로 JOIN하여 users.age > 20인 조회`

**Implementation Details**:
- Update `src/parser_korean.c`
- Implement `parse_korean_join_clause()`:
  - Pattern: `<table1>와 <table2>를 <join_condition>로 {결합|내부결합|INNER JOIN|JOIN}하여 [<where_condition>인] <columns> 조회`
  - Supports 4 variants for flexibility:
    1. `로 결합하여` (pure Korean, concise - recommended)
    2. `로 내부결합하여` (pure Korean, explicit INNER)
    3. `로 INNER JOIN하여` (English keywords, Korean structure)
    4. `로 JOIN하여` (English concise, Korean structure)
  - **Different particles for clarity** (critical design decision):
    - `로/으로` → JOIN condition marker (means/method)
    - `인` → WHERE condition marker (state/attribute)
  - This separation eliminates ambiguity between JOIN and WHERE
- Chaining pattern (3+ tables):
  - First JOIN: `<table1>와 <table2>를 <condition>로 결합하여`
  - Additional JOINs: `<table3>를 <condition>로 결합하여`
  - Each JOIN can use different variant (mixing allowed)
  - Simplified: no need to repeat previous table names
- Particles explained:
  - `와/과` (conjunction) - connects two tables in first JOIN
  - `를/을` (object marker) - marks JOIN target table
  - `로/으로` (method marker) - marks JOIN condition (different from WHERE!)
  - `인` (postfix marker) - marks WHERE condition only
- JOIN condition parsing:
  - Same structure as English: `table.column = table.column`
  - Operators same as English: =, !=, <, >, <=, >=
  - Support logical operators: AND/그리고, OR/또는
- **Both English and Korean parsers generate identical AST**
- Integration with WHERE:
  - `...로 결합하여 <where_condition>인 조회`
  - Clear separation: `로` for JOIN, `인` for WHERE
  - JOIN processed before WHERE
  - Reuse existing Phase 3 WHERE parser for `<where_condition>인` part

**Files to Create**:
- Update `src/parser_korean.c`
- Update `tests/test_parser.c`

**Dependencies**: P4.3, P3.4 (WHERE Parser Korean)

**Acceptance Criteria**:
- [ ] Parses all 4 Korean JOIN variants (결합하여/내부결합하여/INNER JOIN하여/JOIN하여)
- [ ] JOIN condition uses `로/으로` particle marker (different from WHERE)
- [ ] WHERE condition uses `인` particle marker (consistent with Phase 3)
- [ ] Particles (와, 를, 로, 인) work correctly and distinguish JOIN vs WHERE
- [ ] Supports 3+ table chaining with simplified pattern
- [ ] Generates same AST as English parser
- [ ] Integrates with WHERE clause (`로 결합하여 <condition>인 조회`)
- [ ] Table-qualified columns work (table.column)
- [ ] Mixed variant usage in single query works (e.g., first JOIN uses "결합하여", second uses "JOIN하여")
- [ ] All tests pass

**Git Tag**: `P4.4-JOIN-Parser-Korean`

**Complexity**: Medium

---

## Task Category 2: JOIN Execution Algorithm

### Task P4.5: Nested Loop Join Implementation
**Description**: 중첩 루프 조인 알고리즘 구현 (Naive implementation for Phase 4)

**Test Implementation**:
- Create `tests/test_join_executor.c`
- Test basic nested loop join:
  - 2 rows x 3 rows = verify cartesian product before filtering
  - Apply ON condition filtering
  - Verify result row count
- Test join with no matches (empty result)
- Test join with all rows matching
- Test join performance (100 x 100 rows)

**Implementation Details**:
- Create `include/join_executor.h`
- Create `src/join_executor.c`
- Implement Nested Loop Join algorithm:
  ```c
  ResultSet* execute_nested_loop_join(
      Table* left_table,
      Table* right_table,
      ASTNode* on_condition,
      TableSchema* left_schema,
      TableSchema* right_schema
  ) {
      ResultSet* result = result_set_create();

      // Outer loop: iterate left table
      Cursor* left_cursor = table_cursor_create(left_table);
      while (cursor_has_next(left_cursor)) {
          Row* left_row = cursor_get_row(left_cursor);

          // Inner loop: iterate right table
          Cursor* right_cursor = table_cursor_create(right_table);
          while (cursor_has_next(right_cursor)) {
              Row* right_row = cursor_get_row(right_cursor);

              // Evaluate ON condition
              if (evaluate_join_condition(on_condition,
                                         left_row, left_schema,
                                         right_row, right_schema)) {
                  // Create joined row
                  Row* joined_row = create_joined_row(
                      left_row, left_schema,
                      right_row, right_schema
                  );
                  result_set_add_row(result, joined_row);
              }

              cursor_advance(right_cursor);
          }
          cursor_destroy(right_cursor);

          cursor_advance(left_cursor);
      }
      cursor_destroy(left_cursor);

      return result;
  }
  ```
- **Complexity**: O(n * m) where n = left table rows, m = right table rows
- **Note**: This is the baseline for Phase 5 INDEX performance comparison

**Files to Create**:
- `include/join_executor.h` (new)
- `src/join_executor.c` (new)
- `tests/test_join_executor.c` (new)

**Dependencies**: P2.11 (Cursor Implementation), P3.5 (WHERE Evaluator)

**Acceptance Criteria**:
- [ ] Nested loop algorithm implemented
- [ ] Cartesian product generated correctly
- [ ] ON condition filtering works
- [ ] Handles empty tables
- [ ] Memory managed correctly (no leaks)
- [ ] All tests pass

**Git Tag**: `P4.5-Nested-Loop-Join`

**Complexity**: High

---

### Task P4.6: Join Condition Evaluator
**Description**: ON 절 조건 평가 (두 테이블의 행 비교)

**Test Implementation**:
- Update `tests/test_join_executor.c`
- Test ON condition evaluation:
  - `users.id = orders.user_id` → match test
  - `users.age > orders.quantity` → comparison test
  - Complex conditions: `users.id = orders.user_id AND orders.amount > 100`
- Test with different data types (INTEGER, TEXT)
- Test with NULL handling (if applicable)

**Implementation Details**:
- Update `src/join_executor.c`
- Implement join condition evaluator:
  ```c
  bool evaluate_join_condition(
      ASTNode* condition,
      Row* left_row,
      TableSchema* left_schema,
      Row* right_row,
      TableSchema* right_schema
  ) {
      // Similar to WHERE evaluator, but with two row contexts

      // Extract left operand (may be from left_row or right_row)
      Value* left_value = get_join_operand_value(
          condition->condition.left_operand,
          left_row, left_schema,
          right_row, right_schema
      );

      // Extract right operand
      Value* right_value = get_join_operand_value(
          condition->condition.right_operand,
          left_row, left_schema,
          right_row, right_schema
      );

      // Compare values
      return compare_values(left_value,
                           condition->condition.operator,
                           right_value);
  }
  ```
- Extend WHERE evaluator logic to support two-table context
- Handle table-qualified column references: `table.column`
- Support all comparison operators: =, !=, <, >, <=, >=
- Support logical operators: AND, OR
- Type checking: enforce type compatibility

**Files to Create**:
- Update `src/join_executor.c`
- Update `tests/test_join_executor.c`

**Dependencies**: P4.5, P3.5 (WHERE Evaluator)

**Acceptance Criteria**:
- [ ] ON conditions evaluate correctly
- [ ] Table-qualified columns resolved
- [ ] All comparison operators work
- [ ] AND/OR logical operators work
- [ ] Type checking enforced
- [ ] All tests pass

**Git Tag**: `P4.6-Join-Condition-Evaluator`

**Complexity**: Medium

---

### Task P4.7: Multi-table Result Set Builder
**Description**: JOIN 결과 행 생성 (두 테이블 행 병합)

**Test Implementation**:
- Update `tests/test_join_executor.c`
- Test joined row creation:
  - Verify all columns from both tables present
  - Verify column order (left table first, then right table)
  - Verify data values correct
- Test column projection with JOIN:
  - `SELECT users.name, orders.amount FROM users JOIN orders ...`
  - Verify only specified columns returned
- Test duplicate column names handling:
  - Both tables have `id` column
  - Verify table-qualified access works

**Implementation Details**:
- Update `src/join_executor.c`
- Implement joined row builder:
  ```c
  Row* create_joined_row(
      Row* left_row,
      TableSchema* left_schema,
      Row* right_row,
      TableSchema* right_schema
  ) {
      // Create new row with combined schema
      int total_columns = left_schema->column_count +
                         right_schema->column_count;

      Row* joined_row = row_create(total_columns);

      // Copy columns from left table
      for (int i = 0; i < left_schema->column_count; i++) {
          Value* value = row_get_column(left_row, i);
          row_set_column(joined_row, i, value);
      }

      // Copy columns from right table
      int offset = left_schema->column_count;
      for (int i = 0; i < right_schema->column_count; i++) {
          Value* value = row_get_column(right_row, i);
          row_set_column(joined_row, offset + i, value);
      }

      return joined_row;
  }
  ```
- Create joined schema (combine left and right schemas)
- Handle column projection (filter columns based on SELECT clause)
- Disambiguate duplicate column names with table prefixes

**Files to Create**:
- Update `src/join_executor.c`
- Update `tests/test_join_executor.c`

**Dependencies**: P4.6

**Acceptance Criteria**:
- [ ] Joined rows created correctly
- [ ] All columns from both tables included
- [ ] Column projection works
- [ ] Duplicate column names handled
- [ ] Memory managed correctly
- [ ] All tests pass

**Git Tag**: `P4.7-Join-Result-Builder`

**Complexity**: Medium

---

## Task Category 3: Integration & Testing

### Task P4.8: SELECT with JOIN Integration
**Description**: SELECT에 JOIN 실행 통합

**Test Implementation**:
- Update `tests/test_executor.c`
- Test SELECT with JOIN:
  - Basic JOIN: `SELECT * FROM users JOIN orders ON users.id = orders.user_id`
  - Column projection: `SELECT users.name, orders.amount FROM users JOIN orders ON users.id = orders.user_id`
  - JOIN + WHERE: `SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 20`
  - Korean JOIN: `users와 orders를 users.id = orders.user_id로 결합하여 조회`

**Implementation Details**:
- Update `src/executor.c`
- Modify `execute_select()`:
  ```c
  Status execute_select(Executor* executor, ASTNode* ast) {
      Table* table = catalog_lookup_table(executor->catalog,
                                         ast->select.table_name);
      TableSchema* schema = table->schema;

      ResultSet* result;

      // Check if JOIN is present
      if (ast->select.join_clause) {
          // Execute JOIN
          Table* right_table = catalog_lookup_table(
              executor->catalog,
              ast->select.join_clause->right_table
          );

          result = execute_nested_loop_join(
              table,              // left table
              right_table,        // right table
              ast->select.join_clause->on_condition,
              table->schema,
              right_table->schema
          );

          // Apply WHERE filtering on joined result (if present)
          if (ast->select.where_clause) {
              result = filter_result_set(result,
                                        ast->select.where_clause);
          }

      } else {
          // Original SELECT logic (no JOIN)
          result = execute_simple_select(executor, ast);
      }

      // Apply column projection
      result = project_columns(result, ast->select.columns);

      return create_result(STATUS_SUCCESS, result);
  }
  ```
- Integrate nested loop join executor
- Handle WHERE clause filtering after JOIN
- Handle column projection for multi-table results
- Backward compatible with single-table SELECT

**Files to Create**:
- Update `src/executor.c`
- Update `tests/test_executor.c`

**Dependencies**: P4.7

**Acceptance Criteria**:
- [ ] SELECT with JOIN executes correctly
- [ ] Column projection works with JOIN
- [ ] JOIN + WHERE works correctly
- [ ] Both English and Korean syntax work
- [ ] Backward compatible with non-JOIN SELECT
- [ ] All tests pass

**Git Tag**: `P4.8-SELECT-JOIN-Integration`

**Complexity**: Medium

---

### Task P4.9: JOIN Integration Tests
**Description**: JOIN 통합 테스트

**Test Implementation**:
- Update `tests/test_executor.c`
- Comprehensive JOIN test scenarios:
  - `test_join_basic()`:
    - `SELECT * FROM users JOIN orders ON users.id = orders.user_id`
    - Verify correct row count and data
  - `test_join_with_projection()`:
    - `SELECT users.name, orders.amount FROM users JOIN orders ON users.id = orders.user_id`
    - Verify only specified columns returned
  - `test_join_with_where()`:
    - `SELECT * FROM users JOIN orders ON users.id = orders.user_id WHERE users.age > 20`
    - Verify JOIN + WHERE filtering
  - `test_join_no_matches()`:
    - JOIN with ON condition that matches nothing
    - Verify empty result set
  - `test_join_all_matches()`:
    - JOIN where all combinations match
    - Verify cartesian product size
  - `test_join_korean()`:
    - `users와 orders를 users.id = orders.user_id로 결합하여 조회`
    - Verify Korean JOIN syntax
- Test with various data:
  - Small tables (10 rows each)
  - Medium tables (100 rows each)
  - Different join selectivity

**Implementation Details**:
- Set up test tables with sample data:
  - `users` table: id, name, age
  - `orders` table: id, user_id, amount
- Execute JOIN statements
- Verify result set contents:
  - Row count correct
  - Joined data correct
  - ON condition applied correctly
- Test both English and Korean SQL
- Test all comparison operators in ON clause
- Test logical operators (AND, OR) in ON clause

**Files to Create**:
- Update `tests/test_executor.c`

**Dependencies**: P4.8

**Acceptance Criteria**:
- [ ] 15+ JOIN integration tests pass
- [ ] All JOIN scenarios tested
- [ ] Both English and Korean syntax tested
- [ ] Result sets validated
- [ ] All tests pass

**Git Tag**: `P4.9-JOIN-Integration-Tests`

**Complexity**: Medium

---

### Task P4.10: JOIN Edge Cases
**Description**: JOIN 엣지 케이스 테스트

**Test Implementation**:
- Update `tests/test_executor.c`
- Test edge cases:
  - `test_join_empty_left_table()`:
    - JOIN with empty left table
    - Verify empty result
  - `test_join_empty_right_table()`:
    - JOIN with empty right table
    - Verify empty result
  - `test_join_both_empty()`:
    - JOIN with both tables empty
    - Verify empty result
  - `test_join_duplicate_column_names()`:
    - Both tables have column named `id`
    - Verify table-qualified access works
  - `test_join_complex_on_condition()`:
    - ON with AND/OR: `users.id = orders.user_id AND orders.amount > 100`
    - Verify complex condition evaluation
  - `test_join_multiple_conditions()`:
    - `ON users.id = orders.user_id AND users.name = orders.customer_name`
    - Verify multiple join conditions
  - `test_join_with_complex_where()`:
    - JOIN + complex WHERE with AND/OR
    - Verify correct interaction

**Implementation Details**:
- Test boundary conditions
- Test error handling
- Test with large datasets (1000+ rows)
- Verify memory management in edge cases
- Test performance with various selectivity

**Files to Create**:
- Update `tests/test_executor.c`

**Dependencies**: P4.9

**Acceptance Criteria**:
- [ ] Empty table cases handled
- [ ] Duplicate column names handled
- [ ] Complex ON conditions work
- [ ] JOIN + WHERE interaction correct
- [ ] All tests pass

**Git Tag**: `P4.10-JOIN-Edge-Cases`

**Complexity**: Easy

---

### Task P4.11: JOIN Performance Baseline Tests
**Description**: JOIN 성능 테스트 (Phase 5 INDEX 비교를 위한 baseline 기록)

**Test Implementation**:
- Create `tests/test_join_performance.c`
- Performance test scenarios:
  - `test_join_performance_10k_x_10k()`:
    - **CRITICAL**: 10,000 rows x 10,000 rows JOIN
    - Measure query time with `clock_gettime()`
    - Record baseline performance (expected: 500-1000ms)
    - **이 데이터가 Phase 5 INDEX 성능 비교 기준**
  - `test_join_performance_varying_selectivity()`:
    - High selectivity (few matches): measure time
    - Low selectivity (many matches): measure time
    - No matches: measure time
    - All matches (cartesian product): measure time
  - `test_join_with_where_performance()`:
    - JOIN + WHERE on 10,000 x 10,000
    - Measure combined operation time
  - `test_nested_loop_complexity_verification()`:
    - Verify O(n*m) time complexity
    - Test with 100x100, 1000x1000, 10000x10000
    - Confirm quadratic scaling

**Implementation Details**:
- Use large datasets (1,000 - 10,000 rows per table)
- Measure execution time with nanosecond precision:
  ```c
  struct timespec start, end;
  clock_gettime(CLOCK_MONOTONIC, &start);

  // Execute JOIN query
  execute_select(executor, join_ast);

  clock_gettime(CLOCK_MONOTONIC, &end);
  double elapsed_ms = (end.tv_sec - start.tv_sec) * 1000.0 +
                      (end.tv_nsec - start.tv_nsec) / 1000000.0;
  ```
- Test various JOIN selectivity:
  - High selectivity (ON condition matches few rows)
  - Low selectivity (ON condition matches many rows)
- Profile execution:
  - Measure outer loop iterations
  - Measure inner loop iterations
  - Confirm O(n*m) complexity
- **Document baseline results**:
  - Record exact timings
  - Save to `docs/phase4/performance_baseline.md`
  - This will be compared with Phase 5 INDEX results

**Files to Create**:
- `tests/test_join_performance.c` (new)
- `docs/phase4/performance_baseline.md` (new)

**Dependencies**: P4.10

**Acceptance Criteria**:
- [ ] Performance tests implemented
- [ ] 10,000 x 10,000 rows JOIN baseline recorded
- [ ] Execution times measured and documented
- [ ] O(n*m) complexity verified
- [ ] Baseline results saved for Phase 5 comparison
- [ ] All tests pass

**Git Tag**: `P4.11-JOIN-Performance-Baseline`

**Complexity**: Medium

**IMPORTANT NOTE**:
This baseline is critical for Phase 5! The PRD specifies:
- **Before INDEX (Phase 4 완료 후)**: 500-1000ms (O(n*m) Nested Loop Join)
- **After INDEX (Phase 5 완료 후)**: <10ms (O(n*log m) Index Nested Loop Join)
- **Target**: 100배 이상 성능 향상

---

## Task Category 4: Documentation

### Task P4.12: Phase 4 Documentation
**Description**: Phase 4 문서화

**Test Implementation**:
- N/A (documentation task)

**Implementation Details**:
- Create documentation for each task:
  - `docs/phase4/P4.1.md` - JOIN Keyword Tokenization
  - `docs/phase4/P4.2.md` - JOIN AST Nodes
  - `docs/phase4/P4.3.md` - JOIN Parser (English)
  - `docs/phase4/P4.4.md` - JOIN Parser (Korean)
  - `docs/phase4/P4.5.md` - Nested Loop Join Algorithm
  - `docs/phase4/P4.6.md` - Join Condition Evaluator
  - `docs/phase4/P4.7.md` - Multi-table Result Set Builder
  - `docs/phase4/P4.8.md` - SELECT JOIN Integration
  - `docs/phase4/P4.9.md` - JOIN Integration Tests
  - `docs/phase4/P4.10.md` - JOIN Edge Cases
  - `docs/phase4/P4.11.md` - JOIN Performance Baseline
  - `docs/phase4/P4.12.md` - Phase 4 Documentation
- Document JOIN design:
  - Nested Loop Join algorithm explanation
  - AST structure for JOIN
  - ON condition evaluation
  - Multi-table result generation
  - Performance characteristics (O(n*m))
- Document implementation details:
  - Table-qualified column references
  - Column projection with JOIN
  - JOIN + WHERE interaction
  - Korean JOIN syntax
- Include code examples:
  - English JOIN queries
  - Korean JOIN queries
  - Complex JOIN + WHERE examples
- Create usage guide:
  - INNER JOIN syntax
  - ON clause syntax
  - Column selection in JOIN
  - Performance considerations
- Update main README:
  - Add JOIN examples
  - Document new features
  - Update feature list
- **Performance baseline documentation**:
  - `docs/phase4/performance_baseline.md`
  - Baseline measurements for Phase 5 comparison
  - O(n*m) complexity analysis
  - Graphs showing scaling behavior

**Files to Create**:
- `docs/phase4/P4.1.md` through `docs/phase4/P4.12.md`
- `docs/phase4/join_design.md`
- `docs/phase4/performance_baseline.md`
- `docs/phase4/usage_guide.md`
- Update `README.md`

**Dependencies**: P4.11

**Acceptance Criteria**:
- [ ] All 12 tasks documented in Korean
- [ ] Nested Loop Join algorithm explained
- [ ] Code examples included
- [ ] Performance baseline documented
- [ ] Usage guide complete
- [ ] README updated
- [ ] Documentation clear and helpful

**Git Tag**: `P4.12-Phase4-Documentation`

**Complexity**: Medium

---

## Task Summary

### Total Tasks: 12 tasks

**By Complexity**:
- Easy: 3 tasks (P4.1, P4.2, P4.10)
- Medium: 7 tasks (P4.3, P4.4, P4.6, P4.7, P4.8, P4.9, P4.11, P4.12)
- High: 2 tasks (P4.5, performance critical)

**By Category**:
- JOIN Parsing: 4 tasks (P4.1 - P4.4)
- JOIN Execution: 3 tasks (P4.5 - P4.7)
- Integration & Testing: 4 tasks (P4.8 - P4.11)
- Documentation: 1 task (P4.12)

**Completed**: 0/12 tasks (0%)

**Estimated Time**: 35-45 hours

---

## Recommended Implementation Order

### Phase 1: Parsing Infrastructure
1. **P4.1 → P4.4**: Build JOIN parsing support
   - P4.1: Tokenizer support for JOIN keywords
   - P4.2: AST nodes for JOIN clause
   - P4.3: English JOIN parser
   - P4.4: Korean JOIN parser

### Phase 2: Execution Engine
2. **P4.5 → P4.7**: Implement JOIN execution
   - P4.5: Nested Loop Join algorithm (CRITICAL)
   - P4.6: ON condition evaluator
   - P4.7: Multi-table result builder

### Phase 3: Integration
3. **P4.8 → P4.9**: Integrate with SELECT
   - P4.8: SELECT + JOIN integration
   - P4.9: Comprehensive integration tests

### Phase 4: Testing & Baseline
4. **P4.10 → P4.11**: Edge cases and performance
   - P4.10: Edge case testing
   - P4.11: Performance baseline (CRITICAL for Phase 5)

### Phase 5: Documentation
5. **P4.12**: Complete documentation
   - Document all tasks
   - Record performance baseline
   - Create usage guide

---

## Phase 4 Completion Checklist

### Core Functionality
- [ ] JOIN clause parses correctly (English and Korean)
- [ ] INNER JOIN executes correctly
- [ ] ON condition evaluates correctly
- [ ] Table-qualified columns work (table.column)
- [ ] Nested Loop Join algorithm implemented

### Integration
- [ ] SELECT with JOIN works
- [ ] Column projection works with JOIN
- [ ] JOIN + WHERE works correctly
- [ ] Both English and Korean syntax work
- [ ] Multi-table result generation works

### Performance
- [ ] 10,000 x 10,000 rows JOIN executes
- [ ] Performance baseline recorded (500-1000ms expected)
- [ ] O(n*m) complexity verified
- [ ] Baseline documented for Phase 5 comparison

### Quality
- [ ] All tests pass (target: 80+ tests)
- [ ] No memory leaks (Valgrind clean)
- [ ] Code compiles without warnings
- [ ] Edge cases handled

### Documentation
- [ ] All tasks documented in Korean
- [ ] Nested Loop Join algorithm explained
- [ ] Performance baseline documented
- [ ] Usage guide complete
- [ ] README updated with JOIN examples

**Phase 4 is complete when the above checklist is satisfied!**

---

## Connection to Phase 5 (INDEX)

**CRITICAL**: Phase 4 establishes the performance baseline for Phase 5 INDEX optimization!

**Phase 4 Baseline** (No INDEX):
- JOIN Algorithm: Nested Loop Join
- Time Complexity: O(n * m)
- 10K x 10K JOIN: 500-1000ms (expected)
- Technique: Scan right table for every left table row

**Phase 5 Target** (With INDEX):
- JOIN Algorithm: Index Nested Loop Join
- Time Complexity: O(n * log m)
- 10K x 10K JOIN: <10ms (target)
- Technique: B-tree lookup instead of full scan
- **Improvement Goal: 100배 이상**

The performance baseline recorded in P4.11 will be used to validate the dramatic improvement achieved by adding indexes in Phase 5!

---

## Key Learning Objectives

### 1. Relational Algebra
- JOIN operation semantics
- Cartesian product
- Join conditions (theta-join)
- Multi-table query execution

### 2. JOIN Algorithms
- Nested Loop Join algorithm
- Time complexity analysis (O(n*m))
- Performance characteristics
- When NLJ is appropriate (small tables)

### 3. Query Execution
- Multi-table scanning
- Join condition evaluation
- Result set construction
- Column projection with multiple tables

### 4. Bilingual SQL
- Korean JOIN syntax
- Table references in Korean
- AST unification across languages

---

## Technical Highlights

### AST Structure for JOIN
```c
typedef struct ASTNode {
    ASTNodeType type;
    union {
        // ... existing fields ...

        // JOIN clause node
        struct {
            char* left_table;
            char* right_table;
            JoinType join_type;  // INNER (extensible)
            struct ASTNode* on_condition;
        } join_clause;

        // SELECT with JOIN
        struct {
            char** columns;
            int column_count;
            char* table_name;          // Left table
            ASTNode* where_clause;
            ASTNode* join_clause;      // NEW
        } select;
    };
} ASTNode;
```

### Nested Loop Join Algorithm
```c
ResultSet* execute_nested_loop_join(
    Table* left_table,
    Table* right_table,
    ASTNode* on_condition,
    TableSchema* left_schema,
    TableSchema* right_schema
) {
    ResultSet* result = result_set_create();

    // O(n) - Outer loop
    for each row L in left_table {
        // O(m) - Inner loop
        for each row R in right_table {
            // Evaluate ON condition
            if (evaluate_join_condition(on_condition, L, R)) {
                // Create joined row
                Row* joined = create_joined_row(L, R);
                result_set_add_row(result, joined);
            }
        }
    }

    return result;
}
// Total: O(n * m)
```

### SQL Examples

**English JOIN**:
```sql
-- Basic JOIN
SELECT * FROM users INNER JOIN orders ON users.id = orders.user_id;

-- With column projection
SELECT users.name, orders.amount
FROM users
INNER JOIN orders ON users.id = orders.user_id;

-- With WHERE clause
SELECT users.name, orders.amount
FROM users
INNER JOIN orders ON users.id = orders.user_id
WHERE users.age > 20;

-- Complex ON condition
SELECT *
FROM users
INNER JOIN orders ON users.id = orders.user_id AND orders.amount > 100;
```

**Korean JOIN** (4가지 변형 모두 지원):
```sql
-- 변형 1: "결합하여" (간결, 기본 권장 - pure Korean)
users와 orders를 users.id = orders.user_id로 결합하여 모든 컬럼 조회
users와 orders를 users.id = orders.user_id로 결합하여 users.age > 20인 조회

-- 변형 2: "내부결합하여" (INNER 명시 - pure Korean)
users와 orders를 users.id = orders.user_id로 내부결합하여 모든 컬럼 조회
users와 orders를 users.id = orders.user_id로 내부결합하여 users.age > 20인 조회

-- 변형 3: "INNER JOIN하여" (영어 키워드, 한글 구조)
users와 orders를 users.id = orders.user_id로 INNER JOIN하여 모든 컬럼 조회
users와 orders를 users.id = orders.user_id로 INNER JOIN하여 users.age > 20인 조회

-- 변형 4: "JOIN하여" (영어 간결형, 한글 구조)
users와 orders를 users.id = orders.user_id로 JOIN하여 모든 컬럼 조회
users와 orders를 users.id = orders.user_id로 JOIN하여 users.age > 20인 조회

-- 3-table JOIN (모든 변형 사용 가능, 간결한 체이닝)
users와 orders를 users.id = orders.user_id로 결합하여
    products를 orders.product_id = products.id로 결합하여
    모든 컬럼 조회

-- 3-table JOIN + WHERE + column selection (변형 혼용 가능!)
users와 orders를 users.id = orders.user_id로 INNER JOIN하여
    products를 orders.product_id = products.id로 JOIN하여
    users.age > 20 그리고 orders.amount > 100인
    users.name, products.name, orders.amount 조회

-- 4-table JOIN (변형 혼용 예시)
users와 orders를 users.id = orders.user_id로 내부결합하여
    products를 orders.product_id = products.id로 결합하여
    categories를 products.category_id = categories.id로 JOIN하여
    categories.name = 'Electronics'인 모든 컬럼 조회

-- Key distinction: "로" for JOIN vs "인" for WHERE
-- JOIN condition: users.id = orders.user_id로 결합하여
--                                          ^^^ "로" marker
-- WHERE condition: users.age > 20인 조회
--                              ^^ "인" marker
-- This design eliminates confusion between JOIN and WHERE conditions!
```

---

**End of Phase 4 Task Breakdown**
