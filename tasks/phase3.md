# Phase 3: Query Filtering with WHERE Clause - Task Breakdown

**Phase Goal**: WHERE 절을 통한 조건부 쿼리 지원으로 데이터베이스 실용성 향상

---

## 📝 Task Structure Update (2026-01-21)

**중요 변경사항**: P3.6~P3.9가 P3.5로 통합 구현되었습니다.

원래 계획에서는 WHERE Evaluator를 4개 Task로 나누었으나 (P3.6: Condition Evaluator, P3.7: Logical Operators, P3.8: Type Checking, P3.9: Tests), 실제 구현에서는 WHERE 평가기를 하나의 cohesive module로 완성하는 것이 더 적절하다고 판단하여 **P3.5: WHERE Clause Evaluator**로 통합 구현되었습니다.

**결과**:
- 원래 Task 수: 20개
- 실제 Task 수: 16개 (P3.6~P3.9가 P3.5에 통합)
- 완료된 Task: P3.1 ~ P3.5 (5/16, 31.25%)

아래 문서에서 P3.6~P3.9는 참고용으로 유지되며, "✅ P3.5에 통합됨" 표시가 되어 있습니다.

---

**Deliverables**:
- WHERE 절 파싱 및 AST 노드
- 비교 연산자 평가 엔진 (=, !=, <, >, <=, >=)
- 논리 연산자 지원 (AND, OR)
- SELECT/UPDATE/DELETE에 WHERE 통합
- 타입 검증 및 에러 처리
- 포괄적 테스트 및 문서화

**Success Criteria**:
- ✅ WHERE 절이 모든 비교 연산자 지원 (=, !=, <, >, <=, >=)
- ✅ AND/OR로 복합 조건 표현 가능 (그리고, 또는 포함)
- ✅ SELECT/UPDATE/DELETE가 WHERE와 기본 작동 (테스트 보강 필요)
- ✅ 타입 불일치 에러를 명확히 보고 (엄격한 타입 검사)
- 🔄 모든 테스트 통과 (68/100+ 목표, 단위 테스트 완료, 통합 테스트 보강 필요)
- ✅ 한국어 SQL WHERE 절 지원 (파서 및 평가기 완료)

**Current Status**: Core functionality complete (P3.1~P3.5), Integration testing in progress

---

## Task Category 1: WHERE Clause Parsing

### Task P3.1: WHERE Keyword Tokenization
**Description**: Tokenizer에 WHERE 관련 키워드 추가

**Test Implementation**:
- Update `tests/test_tokenizer.c`
- Test WHERE token recognition
- Test AND, OR token recognition
- Test comparison operators: =, !=, <, >, <=, >=
- Test Korean WHERE keywords: "인", "그리고", "또는"

**Implementation Details**:
- Update `include/tokenizer.h`
- Add WHERE, AND, OR token types
- Add comparison operator token types:
  - TOKEN_EQUAL (=)
  - TOKEN_NOT_EQUAL (!=)
  - TOKEN_LESS_THAN (<)
  - TOKEN_GREATER_THAN (>)
  - TOKEN_LESS_EQUAL (<=)
  - TOKEN_GREATER_EQUAL (>=)
- Add Korean keyword tokens:
  - TOKEN_인 (WHERE marker in Korean)
  - TOKEN_그리고 (AND)
  - TOKEN_또는 (OR)
- Update `src/tokenizer.c`
- Add keyword mappings for new tokens
- Handle multi-character operators (!=, <=, >=)
- Test all new tokens

**Files to Create**:
- Update `include/tokenizer.h`
- Update `src/tokenizer.c`
- Update `tests/test_tokenizer.c`

**Dependencies**: P2.2 (SQL Tokenizer Implementation)

**Acceptance Criteria**:
- [ ] WHERE keyword tokenized correctly
- [ ] AND, OR keywords tokenized correctly
- [ ] All comparison operators tokenized (=, !=, <, >, <=, >=)
- [ ] Korean WHERE keywords tokenized ("인", "그리고", "또는")
- [ ] Multi-character operators handled correctly
- [ ] All tests pass

**Git Tag**: `P3.1-WHERE-Keyword-Tokenization`

**Complexity**: Easy

---

### Task P3.2: AST Nodes for WHERE Clause
**Description**: WHERE 절 표현을 위한 AST 노드 추가

**Test Implementation**:
- Update `tests/test_ast.c`
- Test WHERE clause AST node creation
- Test condition node creation
- Test logical operator node creation
- Test AST node memory management

**Implementation Details**:
- Update `include/ast.h`
- Define new AST node types:
  ```c
  typedef enum {
      // ... existing types ...
      AST_WHERE_CLAUSE,
      AST_CONDITION,
      AST_LOGICAL_OP
  } ASTNodeType;
  ```
- Define Condition node structure:
  ```c
  struct {
      struct ASTNode* left_operand;   // Column or literal
      TokenType operator;              // EQUAL, NOT_EQUAL, etc.
      struct ASTNode* right_operand;  // Column or literal
  } condition;
  ```
- Define Logical operator node structure:
  ```c
  struct {
      struct ASTNode* left_condition;
      TokenType operator;              // AND, OR
      struct ASTNode* right_condition;
  } logical_op;
  ```
- Update `src/ast.c`
- Implement AST node creation functions:
  - `ast_create_where_clause()`
  - `ast_create_condition()`
  - `ast_create_logical_op()`
- Implement AST node destruction (handle recursive cleanup)

**Files to Create**:
- Update `include/ast.h`
- Update `src/ast.c`
- Update `tests/test_ast.c`

**Dependencies**: P2.3 (AST Node Structure Definition)

**Acceptance Criteria**:
- [ ] WHERE clause AST nodes defined
- [ ] Condition nodes support all comparison operators
- [ ] Logical operator nodes support AND/OR
- [ ] AST creation functions work correctly
- [ ] Memory properly managed (no leaks)
- [ ] All tests pass

**Git Tag**: `P3.2-WHERE-AST-Nodes`

**Complexity**: Easy

---

### Task P3.3: Parser - WHERE Clause (English)
**Description**: WHERE 절 파싱 로직 (영어 SQL)

**Test Implementation**:
- Update `tests/test_parser.c`
- Test parsing: `WHERE id = 100`
- Test parsing: `WHERE age > 20`
- Test parsing: `WHERE name = 'Alice'`
- Test parsing: `WHERE age >= 18 AND name != 'Bob'`
- Test parsing: `WHERE x < 5 OR y > 10`
- Test error handling for malformed WHERE clauses

**Implementation Details**:
- Update `src/parser_english.c`
- Implement `parse_english_where_clause()`:
  - Entry point for WHERE parsing
  - Expects WHERE keyword
  - Calls `parse_logical_expression()`
- Implement `parse_logical_expression()`:
  - Handles AND/OR with proper precedence
  - AND has higher precedence than OR
  - Left-to-right evaluation
- Implement `parse_condition()`:
  - Parses: `<operand> <operator> <operand>`
  - Operands: column name or literal (INTEGER/TEXT)
  - Operators: =, !=, <, >, <=, >=
- Return WHERE clause AST node
- Error handling:
  - Missing operand
  - Invalid operator
  - Type checking deferred to evaluator

**Files to Create**:
- Update `src/parser_english.c`
- Update `tests/test_parser.c`

**Dependencies**: P3.2

**Acceptance Criteria**:
- [ ] Parses simple WHERE conditions (col = value)
- [ ] Parses all comparison operators
- [ ] Parses INTEGER and TEXT literals
- [ ] Handles AND operator
- [ ] Handles OR operator
- [ ] Handles complex expressions (AND + OR)
- [ ] Proper error messages for malformed WHERE
- [ ] All tests pass

**Git Tag**: `P3.3-WHERE-Parser-English`

**Complexity**: Medium

---

### Task P3.4: Parser - WHERE Clause (Korean)
**Description**: WHERE 절 파싱 로직 (한국어 SQL)

**Test Implementation**:
- Update `tests/test_parser.c`
- Test parsing: `id = 100인`
- Test parsing: `age > 20인`
- Test parsing: `name = 'Alice'인`
- Test parsing: `age >= 18 그리고 name != 'Bob'인`
- Test parsing: `x < 5 또는 y > 10인`
- Test mixed English-Korean WHERE clauses

**Implementation Details**:
- Update `src/parser_korean.c`
- Implement `parse_korean_where_condition()`:
  - Pattern: `<condition> 인`
  - Marker "인" indicates WHERE clause in Korean
- Implement condition parsing:
  - Same structure as English: `<operand> <operator> <operand>`
  - Operators same as English: =, !=, <, >, <=, >=
- Implement logical operator handling:
  - "그리고" for AND
  - "또는" for OR
  - Same precedence rules as English
- **Both English and Korean parsers generate identical AST**
- Integration with existing Korean statement parsers:
  - SELECT: `users에서 age > 20인 모든 컬럼 조회`
  - UPDATE: `users에서 id = 1인 것의 name을 'Bob'으로 수정`
  - DELETE: `users에서 age < 18인 것 삭제`

**Files to Create**:
- Update `src/parser_korean.c`
- Update `tests/test_parser.c`

**Dependencies**: P3.3

**Acceptance Criteria**:
- [ ] Parses Korean WHERE conditions (조건인)
- [ ] Handles "그리고" (AND)
- [ ] Handles "또는" (OR)
- [ ] Generates same AST as English parser
- [ ] Integrates with SELECT/UPDATE/DELETE
- [ ] All tests pass

**Git Tag**: `P3.4-WHERE-Parser-Korean`

**Complexity**: Medium

---

### Task P3.5: WHERE Clause Evaluator (통합: P3.5~P3.9)
**Description**: WHERE 절 평가 엔진 (Condition Evaluator + Logical Operators + Type Checking + Tests 통합)

**Note**: 실제 구현에서 P3.5는 P3.6~P3.9의 내용을 모두 포함하여 완전한 WHERE 평가기로 구현되었습니다.

**Test Implementation**:
- Update `tests/test_executor.c` (27개 신규 테스트 추가)
- Test INTEGER comparisons:
  - Equality: `10 = 10` → true, `10 = 20` → false
  - Inequality: `10 != 20` → true
  - All operators: =, !=, <, >, <=, >=
- Test TEXT comparisons:
  - Equality: `'Alice' = 'Alice'` → true
  - Lexicographic: `'Alice' < 'Bob'` → true
  - All operators with strcmp()
- Test logical operators:
  - AND evaluation (true AND true → true, etc.)
  - OR evaluation (true OR false → true, etc.)
  - Korean operators: 그리고, 또는
  - Short-circuit evaluation
- Test complex expressions:
  - `(age > 18) AND (name = 'Alice')`
  - `(age < 18) OR (age > 65)`
  - Nested conditions
- Test type checking:
  - Type mismatch: `age = 'text'` → false
  - Valid comparisons: `age = 20` → OK
- Integration tests:
  - SELECT with WHERE filtering
  - UPDATE with WHERE filtering
  - DELETE with WHERE filtering

**Implementation Details**:
- Create `include/where_evaluator.h`
- Create `src/where_evaluator.c`
- Define evaluator interface:
  ```c
  bool where_evaluate(ASTNode* where, const Row* row, const TableSchema* schema);
  ```
- Implement recursive AST evaluation:
  - `evaluate_condition()` - 비교 연산자 평가
  - `evaluate_logical_op()` - AND/OR 논리 연산자 (단락 평가)
  - `evaluate_operand()` - IDENTIFIER/LITERAL 값 추출
  - `compare_values()` - 타입별 값 비교
- Implement INTEGER comparison (all 6 operators)
- Implement TEXT comparison using strcmp()
- Implement short-circuit evaluation:
  - AND: if left is false, don't evaluate right
  - OR: if left is true, don't evaluate right
- Type checking:
  - Strict type matching (no coercion)
  - INTEGER == INTEGER, TEXT == TEXT
  - Type mismatch → false
- Zero memory allocation (모든 값 차용)
- Integrate with Executor:
  - Update `execute_select()` - WHERE 필터링
  - Update `execute_update()` - WHERE 필터링
  - Update `execute_delete()` - WHERE 필터링

**Files to Create/Update**:
- `include/where_evaluator.h` (신규)
- `src/where_evaluator.c` (신규)
- `src/executor.c` (수정 - WHERE 통합)
- `tests/test_executor.c` (수정 - 27개 테스트 추가)
- `docs/phase3/P3.5.md` (문서화)

**Dependencies**: P3.4, P2.12 (Row Serialization)

**Acceptance Criteria**:
- [x] INTEGER comparisons work for all 6 operators
- [x] TEXT comparisons work for all 6 operators
- [x] AND/OR operators work correctly
- [x] Short-circuit evaluation implemented
- [x] Korean operators (그리고, 또는) supported
- [x] Type checking prevents invalid comparisons
- [x] Can evaluate conditions against Row data
- [x] Nested logical operators handled
- [x] Integration with SELECT/UPDATE/DELETE
- [x] Zero memory allocation (no mallocs)
- [x] No memory leaks (Valgrind verified)
- [x] All tests pass (54 tests → 68 tests after Korean parser fix)

**Git Tag**: `P3.5-WHERE-Evaluator`

**Complexity**: High (통합 구현)

**구현 세부사항**:
이 Task는 원래 P3.6~P3.9로 나뉘어져 있었으나, 실제 구현에서는 WHERE 평가기를 하나의 cohesive module로 완성하는 것이 더 적절하다고 판단하여 통합 구현되었습니다.

- P3.6 내용: Condition Evaluator (비교 연산자)
- P3.7 내용: Logical Operator Evaluation (AND/OR, 단락 평가)
- P3.8 내용: Type Checking (엄격한 타입 검사)
- P3.9 내용: Evaluator Tests (27개 포괄적 테스트)

**통합 구현의 장점**:
1. WHERE 평가기는 논리적으로 하나의 모듈
2. 부분 구현보다 완전한 형태가 더 안정적
3. 테스트 작성 시 전체 기능을 고려 가능
4. 한 번의 커밋으로 완전한 기능 제공

---

## Task Category 2: WHERE Evaluation Engine

**Note**: P3.6~P3.9는 실제 구현에서 P3.5로 통합되었습니다. 아래 섹션은 참고용으로 유지합니다.

---

### Task P3.6: Condition Evaluator ✅ (P3.5에 통합됨)
**Description**: WHERE 조건 평가 엔진

**Status**: ✅ **P3.5에 통합 구현 완료**

**Test Implementation**:
- Create `tests/test_evaluator.c`
- Test INTEGER comparisons:
  - Equality: `10 = 10` → true, `10 = 20` → false
  - Inequality: `10 != 20` → true
  - Less than: `5 < 10` → true
  - Greater than: `15 > 10` → true
  - Less equal: `10 <= 10` → true, `5 <= 10` → true
  - Greater equal: `10 >= 10` → true, `15 >= 10` → true
- Test TEXT comparisons:
  - Equality: `'Alice' = 'Alice'` → true
  - Inequality: `'Alice' != 'Bob'` → true
  - Lexicographic: `'Alice' < 'Bob'` → true
- Test with actual Row data

**Implementation Details**:
- Create `include/evaluator.h`
- Create `src/evaluator.c`
- Define evaluator interface:
  ```c
  bool evaluate_where_clause(ASTNode* where, Row* row, TableSchema* schema);
  bool evaluate_condition(ASTNode* condition, Row* row, TableSchema* schema);
  Value* get_operand_value(ASTNode* operand, Row* row, TableSchema* schema);
  ```
- Implement `evaluate_condition()`:
  - Extract left and right operand values
  - Apply comparison operator
  - Return true/false
- Implement INTEGER comparison:
  - All operators: =, !=, <, >, <=, >=
  - Direct integer comparison
- Implement TEXT comparison:
  - Use `strcmp()` for all operators
  - `=` → strcmp == 0
  - `<` → strcmp < 0
  - etc.
- Implement `get_operand_value()`:
  - If operand is column: lookup in row using schema
  - If operand is literal: return literal value
- Error handling:
  - Column not found in schema
  - NULL values (future enhancement)

**Files to Create**:
- `include/evaluator.h`
- `src/evaluator.c`
- `tests/test_evaluator.c`

**Dependencies**: P3.5, P2.12 (Row Serialization)

**Acceptance Criteria**:
- [ ] INTEGER comparisons work for all operators
- [ ] TEXT comparisons work for all operators
- [ ] Can evaluate conditions against Row data
- [ ] Column values extracted correctly from Row
- [ ] Literal values handled correctly
- [ ] All tests pass
- [ ] No memory leaks

**Git Tag**: `P3.6-Condition-Evaluator`

**Complexity**: Medium

---

### Task P3.7: Logical Operator Evaluation ✅ (P3.5에 통합됨)
**Description**: AND/OR 논리 연산자 평가

**Status**: ✅ **P3.5에 통합 구현 완료**

**Test Implementation**:
- Update `tests/test_evaluator.c`
- Test AND evaluation:
  - `true AND true` → true
  - `true AND false` → false
  - `false AND true` → false
  - `false AND false` → false
- Test OR evaluation:
  - `true OR true` → true
  - `true OR false` → true
  - `false OR true` → true
  - `false OR false` → false
- Test complex expressions:
  - `(age > 18) AND (name = 'Alice')`
  - `(age < 18) OR (age > 65)`
  - `(a = 1) AND (b = 2) OR (c = 3)`
- Test short-circuit evaluation (optimization)

**Implementation Details**:
- Update `src/evaluator.c`
- Implement `evaluate_logical_op()`:
  ```c
  bool evaluate_logical_op(ASTNode* logical_op, Row* row, TableSchema* schema) {
      bool left = evaluate_where_clause(logical_op->logical_op.left_condition, row, schema);

      if (logical_op->logical_op.operator == TOKEN_AND) {
          if (!left) return false;  // Short-circuit
          return evaluate_where_clause(logical_op->logical_op.right_condition, row, schema);
      } else if (logical_op->logical_op.operator == TOKEN_OR) {
          if (left) return true;  // Short-circuit
          return evaluate_where_clause(logical_op->logical_op.right_condition, row, schema);
      }

      return false;
  }
  ```
- Implement short-circuit evaluation:
  - AND: if left is false, don't evaluate right
  - OR: if left is true, don't evaluate right
  - Performance optimization
- Update `evaluate_where_clause()`:
  - Dispatch to `evaluate_condition()` or `evaluate_logical_op()`
- Handle nested logical operators (recursive evaluation)

**Files to Create**:
- Update `src/evaluator.c`
- Update `tests/test_evaluator.c`

**Dependencies**: P3.6

**Acceptance Criteria**:
- [ ] AND operator works correctly
- [ ] OR operator works correctly
- [ ] Short-circuit evaluation implemented
- [ ] Nested logical operators handled
- [ ] Complex expressions evaluated correctly
- [ ] All tests pass

**Git Tag**: `P3.7-Logical-Operator-Evaluation`

**Complexity**: Easy

---

### Task P3.8: Type Checking in WHERE ✅ (P3.5에 통합됨)
**Description**: WHERE 절 타입 검증

**Status**: ✅ **P3.5에 통합 구현 완료**

**Test Implementation**:
- Update `tests/test_evaluator.c`
- Test type mismatch errors:
  - `age = 'text'` → error (INTEGER column vs TEXT literal)
  - `name = 100` → error (TEXT column vs INTEGER literal)
  - `10 = 'text'` → error (INTEGER vs TEXT literal)
- Test valid type comparisons:
  - `age = 20` → OK (INTEGER vs INTEGER)
  - `name = 'Alice'` → OK (TEXT vs TEXT)

**Implementation Details**:
- Update `src/evaluator.c`
- Add type checking to `evaluate_condition()`:
  ```c
  Value* left = get_operand_value(condition->condition.left_operand, row, schema);
  Value* right = get_operand_value(condition->condition.right_operand, row, schema);

  // Type checking
  if (left->type != right->type) {
      fprintf(stderr, "Error: Type mismatch in WHERE clause\n");
      return false;
  }
  ```
- Define Value structure with type information:
  ```c
  typedef struct {
      DataType type;  // INTEGER or TEXT
      union {
          int64_t integer_value;
          char* text_value;
      };
  } Value;
  ```
- Update `get_operand_value()` to include type info
- Provide clear error messages:
  - "Type mismatch: cannot compare INTEGER with TEXT"
  - Include column name and values in error

**Files to Create**:
- Update `src/evaluator.c`
- Update `include/evaluator.h` (Value struct)
- Update `tests/test_evaluator.c`

**Dependencies**: P3.7

**Acceptance Criteria**:
- [ ] Type mismatches detected
- [ ] Clear error messages provided
- [ ] Valid type comparisons work
- [ ] Both INTEGER and TEXT types checked
- [ ] All tests pass

**Git Tag**: `P3.8-WHERE-Type-Checking`

**Complexity**: Medium

---

### Task P3.9: Evaluator Tests ✅ (P3.5에 통합됨)
**Description**: Evaluator 종합 테스트

**Status**: ✅ **P3.5에 통합 구현 완료**

**Test Implementation**:
- Update `tests/test_evaluator.c`
- Comprehensive evaluator test suite:
  - `test_evaluate_condition_integer()` - all INTEGER operators
  - `test_evaluate_condition_text()` - all TEXT operators
  - `test_evaluate_logical_ops()` - AND/OR combinations
  - `test_evaluate_complex_expressions()` - nested conditions
  - `test_evaluate_type_mismatch_error()` - type errors
  - `test_evaluate_with_row_data()` - full integration
- Test edge cases:
  - Empty string comparisons
  - Large integer values
  - Special characters in TEXT
- Performance tests:
  - Evaluate 1000+ rows with WHERE
  - Verify short-circuit optimization

**Implementation Details**:
- Create comprehensive test data:
  - Sample TableSchema with INTEGER and TEXT columns
  - Sample Row instances with various data
- Test all comparison operators on both types
- Test all logical operator combinations
- Verify AST traversal is correct
- Measure evaluation performance
- Check memory management (no leaks in repeated evaluations)

**Files to Create**:
- Update `tests/test_evaluator.c`

**Dependencies**: P3.8

**Acceptance Criteria**:
- [ ] 20+ evaluator tests implemented
- [ ] All operators tested thoroughly
- [ ] Edge cases covered
- [ ] Integration with Row/Schema verified
- [ ] Performance acceptable
- [ ] No memory leaks
- [ ] All tests pass

**Git Tag**: `P3.9-Evaluator-Tests`

**Complexity**: Medium

---

## Task Category 3: SELECT with WHERE

### Task P3.10: execute_select with WHERE
**Description**: SELECT에 WHERE 필터링 통합

**Test Implementation**:
- Update `tests/test_executor.c`
- Test SELECT with WHERE filtering
- Test SELECT without WHERE (existing behavior)
- Verify only matching rows returned

**Implementation Details**:
- Update `src/executor.c`
- Modify `execute_select()`:
  ```c
  Status execute_select(Executor* executor, ASTNode* ast) {
      // ... lookup table, setup cursor ...

      while (cursor_has_next(cursor)) {
          Row* row = cursor_get_row(cursor);

          // NEW: WHERE filtering
          if (ast->select.where_clause) {
              bool matches = evaluate_where_clause(
                  ast->select.where_clause,
                  row,
                  schema
              );

              if (!matches) {
                  cursor_advance(cursor);
                  continue;  // Skip this row
              }
          }

          // Add row to result set
          result_set_add_row(result, row);
          cursor_advance(cursor);
      }

      return STATUS_SUCCESS;
  }
  ```
- Add WHERE clause field to SelectNode AST:
  ```c
  struct {
      char** columns;
      int column_count;
      char* table_name;
      ASTNode* where_clause;  // NEW
  } select;
  ```
- Update SELECT parser to populate where_clause
- No WHERE clause → NULL → select all rows (backward compatible)

**Files to Create**:
- Update `src/executor.c`
- Update `include/ast.h` (SelectNode structure)
- Update `src/parser_english.c` (parse WHERE in SELECT)
- Update `src/parser_korean.c` (parse WHERE in SELECT)
- Update `tests/test_executor.c`

**Dependencies**: P3.9

**Acceptance Criteria**:
- [ ] SELECT with WHERE filters rows correctly
- [ ] SELECT without WHERE returns all rows
- [ ] WHERE evaluation integrated smoothly
- [ ] Performance acceptable (no duplicate scans)
- [ ] All tests pass

**Git Tag**: `P3.10-SELECT-WHERE-Integration`

**Complexity**: Medium

---

### Task P3.11: SELECT WHERE Integration Tests
**Description**: SELECT WHERE 통합 테스트

**Test Implementation**:
- Update `tests/test_executor.c`
- Test comprehensive SELECT WHERE scenarios:
  - `test_select_where_equality()`:
    - `SELECT * FROM users WHERE id = 1`
    - Verify exactly 1 row returned
  - `test_select_where_range()`:
    - `SELECT * FROM users WHERE age > 20`
    - Verify all matching rows returned
  - `test_select_where_and()`:
    - `SELECT * FROM users WHERE age > 20 AND name = 'Alice'`
    - Verify AND logic works
  - `test_select_where_or()`:
    - `SELECT * FROM users WHERE age < 18 OR age > 65`
    - Verify OR logic works
  - `test_select_where_korean()`:
    - `users에서 age > 20인 모든 컬럼 조회`
    - Verify Korean WHERE syntax
  - `test_select_where_column_projection()`:
    - `SELECT name FROM users WHERE age > 20`
    - Verify column selection + WHERE
- Test with various data:
  - Empty table with WHERE
  - All rows match WHERE
  - No rows match WHERE
  - Partial match

**Implementation Details**:
- Set up test tables with sample data
- Execute SELECT statements with WHERE
- Verify result set contents:
  - Row count correct
  - Rows match WHERE condition
  - Non-matching rows excluded
- Test both English and Korean SQL
- Test all comparison operators
- Test all logical operators

**Files to Create**:
- Update `tests/test_executor.c`

**Dependencies**: P3.10

**Acceptance Criteria**:
- [ ] 10+ SELECT WHERE tests pass
- [ ] All operators tested in SELECT context
- [ ] Both English and Korean syntax tested
- [ ] Result sets validated
- [ ] Edge cases handled
- [ ] All tests pass

**Git Tag**: `P3.11-SELECT-WHERE-Tests`

**Complexity**: Medium

---

### Task P3.12: SELECT WHERE Edge Cases
**Description**: SELECT WHERE 엣지 케이스

**Test Implementation**:
- Update `tests/test_executor.c`
- Test edge cases:
  - `test_select_where_empty_result()`:
    - WHERE matches no rows
    - Verify empty result set
  - `test_select_where_all_rows()`:
    - WHERE matches all rows
    - Verify same as SELECT without WHERE
  - `test_select_where_invalid_column()`:
    - WHERE references non-existent column
    - Verify error reported
  - `test_select_where_complex_expression()`:
    - Deeply nested AND/OR
    - Verify correct evaluation
  - `test_select_where_special_characters()`:
    - TEXT values with special chars: `name = 'O''Brien'`
    - Verify correct matching

**Implementation Details**:
- Test boundary conditions
- Test error handling
- Test performance with complex WHERE
- Verify memory management in edge cases
- Test with large result sets (1000+ rows)

**Files to Create**:
- Update `tests/test_executor.c`

**Dependencies**: P3.11

**Acceptance Criteria**:
- [ ] Empty result set handled correctly
- [ ] All rows matching handled correctly
- [ ] Invalid column errors reported
- [ ] Complex expressions work
- [ ] Special characters handled
- [ ] All tests pass

**Git Tag**: `P3.12-SELECT-WHERE-Edge-Cases`

**Complexity**: Easy

---

## Task Category 4: UPDATE/DELETE with WHERE

### Task P3.13: execute_update with WHERE
**Description**: UPDATE에 WHERE 필터링 통합

**Test Implementation**:
- Update `tests/test_executor.c`
- Test UPDATE with WHERE
- Test UPDATE without WHERE (update all rows)
- Verify rows_affected count

**Implementation Details**:
- Update `src/executor.c`
- Modify `execute_update()`:
  ```c
  Status execute_update(Executor* executor, ASTNode* ast) {
      // ... lookup table, setup cursor ...

      int rows_affected = 0;

      while (cursor_has_next(cursor)) {
          Row* row = cursor_get_row(cursor);

          // WHERE filtering
          if (ast->update.where_clause) {
              bool matches = evaluate_where_clause(
                  ast->update.where_clause,
                  row,
                  schema
              );

              if (!matches) {
                  cursor_advance(cursor);
                  continue;  // Skip this row
              }
          }

          // Update the row
          update_row_column(row, schema, column_name, new_value);

          // Write back to B-tree
          btree_update(cursor, serialize_row(row, schema));

          rows_affected++;
          cursor_advance(cursor);
      }

      return create_result(STATUS_SUCCESS, rows_affected);
  }
  ```
- Add WHERE clause field to UpdateNode AST
- Update UPDATE parser to parse WHERE clause
- Track rows_affected accurately
- Support UPDATE without WHERE (updates all rows)

**Files to Create**:
- Update `src/executor.c`
- Update `include/ast.h` (UpdateNode structure)
- Update `src/parser_english.c`
- Update `src/parser_korean.c`
- Update `tests/test_executor.c`

**Dependencies**: P3.12

**Acceptance Criteria**:
- [ ] UPDATE with WHERE updates only matching rows
- [ ] UPDATE without WHERE updates all rows
- [ ] rows_affected count is accurate
- [ ] Non-matching rows unchanged
- [ ] All tests pass

**Git Tag**: `P3.13-UPDATE-WHERE-Integration`

**Complexity**: Medium

---

### Task P3.14: execute_delete with WHERE
**Description**: DELETE에 WHERE 필터링 통합

**Test Implementation**:
- Update `tests/test_executor.c`
- Test DELETE with WHERE
- Test DELETE without WHERE (delete all rows)
- Verify rows_affected count

**Implementation Details**:
- Update `src/executor.c`
- Modify `execute_delete()`:
  ```c
  Status execute_delete(Executor* executor, ASTNode* ast) {
      // ... lookup table, setup cursor ...

      // First pass: collect keys to delete
      int64_t* keys_to_delete = NULL;
      int delete_count = 0;

      while (cursor_has_next(cursor)) {
          Row* row = cursor_get_row(cursor);

          // WHERE filtering
          if (ast->delete.where_clause) {
              bool matches = evaluate_where_clause(
                  ast->delete.where_clause,
                  row,
                  schema
              );

              if (!matches) {
                  cursor_advance(cursor);
                  continue;
              }
          }

          // Collect PRIMARY KEY for deletion
          keys_to_delete = realloc(keys_to_delete, ...);
          keys_to_delete[delete_count++] = row_get_primary_key(row, schema);

          cursor_advance(cursor);
      }

      // Second pass: delete by key (avoid cursor invalidation)
      for (int i = 0; i < delete_count; i++) {
          btree_delete(table->btree, keys_to_delete[i]);
      }

      free(keys_to_delete);
      return create_result(STATUS_SUCCESS, delete_count);
  }
  ```
- Add WHERE clause field to DeleteNode AST
- Update DELETE parser to parse WHERE clause
- Use two-pass deletion to avoid cursor invalidation:
  1. Scan and collect keys
  2. Delete by keys
- Track rows_affected accurately
- Support DELETE without WHERE (deletes all rows)

**Files to Create**:
- Update `src/executor.c`
- Update `include/ast.h` (DeleteNode structure)
- Update `src/parser_english.c`
- Update `src/parser_korean.c`
- Update `tests/test_executor.c`

**Dependencies**: P3.13

**Acceptance Criteria**:
- [ ] DELETE with WHERE deletes only matching rows
- [ ] DELETE without WHERE deletes all rows
- [ ] rows_affected count is accurate
- [ ] Non-matching rows preserved
- [ ] No cursor invalidation issues
- [ ] All tests pass

**Git Tag**: `P3.14-DELETE-WHERE-Integration`

**Complexity**: Medium

---

### Task P3.15: UPDATE/DELETE WHERE Tests
**Description**: UPDATE/DELETE WHERE 테스트

**Test Implementation**:
- Update `tests/test_executor.c`
- Comprehensive UPDATE WHERE tests:
  - `test_update_where_basic()`:
    - `UPDATE users SET name = 'Bob' WHERE id = 1`
    - Verify only row 1 updated
  - `test_update_where_multiple_rows()`:
    - `UPDATE users SET status = 'active' WHERE age > 18`
    - Verify multiple rows updated
  - `test_update_where_no_match()`:
    - `UPDATE users SET name = 'X' WHERE id = 9999`
    - Verify 0 rows updated
  - `test_update_without_where()`:
    - `UPDATE users SET status = 'inactive'`
    - Verify all rows updated
- Comprehensive DELETE WHERE tests:
  - `test_delete_where_basic()`:
    - `DELETE FROM users WHERE id = 1`
    - Verify only row 1 deleted
  - `test_delete_where_multiple_rows()`:
    - `DELETE FROM users WHERE age < 18`
    - Verify multiple rows deleted
  - `test_delete_where_complex()`:
    - `DELETE FROM users WHERE age < 18 OR age > 65`
    - Verify complex WHERE logic
  - `test_delete_without_where()`:
    - `DELETE FROM users`
    - Verify all rows deleted
- Test both English and Korean syntax

**Implementation Details**:
- Set up test tables with known data
- Execute UPDATE/DELETE with WHERE
- Query table to verify changes
- Check rows_affected counts
- Test with various WHERE conditions
- Verify data integrity after operations

**Files to Create**:
- Update `tests/test_executor.c`

**Dependencies**: P3.14

**Acceptance Criteria**:
- [ ] 10+ UPDATE WHERE tests pass
- [ ] 10+ DELETE WHERE tests pass
- [ ] Both English and Korean tested
- [ ] rows_affected verified
- [ ] Data integrity maintained
- [ ] All tests pass

**Git Tag**: `P3.15-UPDATE-DELETE-WHERE-Tests`

**Complexity**: Medium

---

### Task P3.16: UPDATE/DELETE WHERE Edge Cases
**Description**: UPDATE/DELETE WHERE 엣지 케이스

**Test Implementation**:
- Update `tests/test_executor.c`
- Test edge cases:
  - `test_update_where_no_rows_match()`:
    - WHERE false for all rows
    - Verify 0 rows affected
  - `test_update_where_all_rows_match()`:
    - WHERE true for all rows
    - Verify all rows affected
  - `test_delete_where_empty_table()`:
    - DELETE with WHERE on empty table
    - Verify no errors
  - `test_update_primary_key_with_where()`:
    - UPDATE id = 999 WHERE id = 1
    - Handle PRIMARY KEY update constraints
  - `test_delete_then_reinsert()`:
    - DELETE with WHERE, then INSERT same key
    - Verify PRIMARY KEY reusable

**Implementation Details**:
- Test boundary conditions
- Test error scenarios
- Verify persistence after UPDATE/DELETE
- Test with large datasets (1000+ rows)
- Verify no memory leaks in repeated operations

**Files to Create**:
- Update `tests/test_executor.c`

**Dependencies**: P3.15

**Acceptance Criteria**:
- [ ] Zero rows affected handled
- [ ] All rows affected handled
- [ ] Empty table operations work
- [ ] PRIMARY KEY constraints enforced
- [ ] Data persistence verified
- [ ] No memory leaks
- [ ] All tests pass

**Git Tag**: `P3.16-UPDATE-DELETE-WHERE-Edge-Cases`

**Complexity**: Easy

---

## Task Category 5: Integration & Documentation

### Task P3.17: REPL WHERE Support
**Description**: REPL에서 WHERE 쿼리 지원

**Test Implementation**:
- Update `tests/test_repl.c`
- Test REPL WHERE query execution
- Test result formatting with WHERE queries
- Test error reporting for invalid WHERE

**Implementation Details**:
- Update `src/repl.c`
- WHERE queries already work (executor handles it)
- Verify result formatting:
  - Display filtered results correctly
  - Show accurate row counts
- Test interactive WHERE queries:
  ```
  mojodb> SELECT * FROM users WHERE age > 20;
  id | name    | age
  ---|---------|----
  2  | Bob     | 30
  3  | Charlie | 25
  2 rows returned.
  ```
- Test Korean WHERE queries:
  ```
  mojodb> users에서 age > 20인 모든 컬럼 조회
  id | name    | age
  ---|---------|----
  2  | Bob     | 30
  3  | Charlie | 25
  2 rows returned.
  ```
- Verify error messages for malformed WHERE
- Test multi-line WHERE queries

**Files to Create**:
- Update `src/repl.c`
- Update `tests/test_repl.c`

**Dependencies**: P3.16

**Acceptance Criteria**:
- [ ] WHERE queries execute in REPL
- [ ] Results formatted correctly
- [ ] Row counts accurate
- [ ] Both English and Korean work
- [ ] Error messages clear
- [ ] All tests pass

**Git Tag**: `P3.17-REPL-WHERE-Support`

**Complexity**: Easy

---

### Task P3.18: Phase 3 Integration Tests
**Description**: Phase 3 end-to-end 통합 테스트

**Test Implementation**:
- Create `tests/test_phase3_integration.c`
- Comprehensive end-to-end tests:
  - `test_phase3_complete_workflow()`:
    - CREATE TABLE
    - INSERT multiple rows
    - SELECT with various WHERE conditions
    - UPDATE with WHERE
    - DELETE with WHERE
    - Verify data integrity throughout
  - `test_phase3_complex_where()`:
    - Complex AND/OR combinations
    - All comparison operators
    - Mixed INTEGER and TEXT conditions
  - `test_phase3_korean_sql()`:
    - Full workflow in Korean SQL
    - WHERE clause in Korean
  - `test_phase3_persistence()`:
    - Operations with WHERE
    - Close database
    - Reopen and verify changes persisted
  - `test_phase3_mixed_statements()`:
    - Mix of English and Korean SQL
    - WHERE in both languages
    - Verify identical behavior

**Implementation Details**:
- Create realistic test scenarios
- Test full database lifecycle
- Verify all Phase 3 features work together
- Test with various data volumes (100-1000 rows)
- Verify data integrity after complex operations
- Check memory management across operations
- Test error recovery

**Files to Create**:
- `tests/test_phase3_integration.c`

**Dependencies**: P3.17

**Acceptance Criteria**:
- [ ] 15-20 integration tests implemented
- [ ] Complete workflows tested
- [ ] Both languages tested end-to-end
- [ ] Persistence verified
- [ ] Data integrity maintained
- [ ] No memory leaks
- [ ] All tests pass

**Git Tag**: `P3.18-Phase3-Integration-Tests`

**Complexity**: High

---

### Task P3.19: Performance Tests
**Description**: WHERE 절 성능 테스트

**Test Implementation**:
- Update `tests/test_phase3_integration.c`
- Performance test scenarios:
  - `test_where_performance_large_table()`:
    - Table with 10,000 rows
    - SELECT with WHERE (various selectivity)
    - Measure query time
  - `test_where_performance_complex_logic()`:
    - Complex AND/OR expressions
    - Deeply nested conditions
    - Measure evaluation overhead
  - `test_where_short_circuit_optimization()`:
    - Verify short-circuit AND/OR
    - Measure performance benefit
  - `test_update_delete_performance()`:
    - UPDATE/DELETE 1000+ rows with WHERE
    - Measure operation time
- Benchmark results:
  - Record execution times
  - Compare with/without WHERE
  - Document performance characteristics

**Implementation Details**:
- Use large datasets (1000-10000 rows)
- Measure execution time with high precision
- Test various WHERE selectivity:
  - High selectivity (few rows match)
  - Low selectivity (many rows match)
  - No matches
  - All matches
- Profile evaluator performance
- Identify optimization opportunities
- Document performance results

**Files to Create**:
- Update `tests/test_phase3_integration.c`
- Create `docs/phase3/performance.md` (benchmark results)

**Dependencies**: P3.18

**Acceptance Criteria**:
- [ ] Performance tests implemented
- [ ] Large datasets tested (10,000+ rows)
- [ ] Execution times measured
- [ ] Performance acceptable
- [ ] Short-circuit optimization verified
- [ ] Results documented
- [ ] All tests pass

**Git Tag**: `P3.19-WHERE-Performance-Tests`

**Complexity**: Medium

---

### Task P3.20: Documentation
**Description**: Phase 3 문서화

**Test Implementation**:
- N/A (documentation task)

**Implementation Details**:
- Create documentation for each task:
  - `docs/phase3/P3.1.md` - WHERE Keyword Tokenization
  - `docs/phase3/P3.2.md` - WHERE AST Nodes
  - ... (all 20 tasks)
- Document WHERE clause design:
  - AST structure
  - Evaluation algorithm
  - Type system
  - Operator precedence
- Document implementation details:
  - Comparison operators
  - Logical operators (short-circuit)
  - Integration with SELECT/UPDATE/DELETE
  - Korean WHERE syntax
- Include code examples:
  - English WHERE queries
  - Korean WHERE queries
  - Complex expressions
- Create usage guide:
  - WHERE clause syntax
  - Supported operators
  - Type compatibility
  - Error messages
- Update main README:
  - Add WHERE clause examples
  - Document new features
  - Update feature list

**Files to Create**:
- `docs/phase3/P3.1.md` through `docs/phase3/P3.20.md`
- `docs/phase3/where_clause_design.md`
- `docs/phase3/usage_guide.md`
- Update `README.md`

**Dependencies**: P3.19

**Acceptance Criteria**:
- [ ] All 20 tasks documented in Korean
- [ ] Design decisions explained
- [ ] Code examples included
- [ ] Usage guide complete
- [ ] README updated
- [ ] Documentation clear and helpful

**Git Tag**: `P3.20-Phase3-Documentation`

**Complexity**: Medium

---

## Task Summary

### Total Tasks: 16 (원래 20개, P3.6~P3.9가 P3.5에 통합됨)

**By Complexity**:
- Easy: 3 tasks (P3.1, P3.2, P3.12, P3.16, P3.17)
- Medium: 11 tasks (P3.3, P3.4, P3.10, P3.11, P3.13, P3.14, P3.15, P3.19, P3.20)
- High: 2 tasks (P3.5-통합, P3.18)

**By Category**:
- WHERE Clause Parsing: 5 tasks (P3.1 - P3.5)
  - P3.1: Tokenization ✅
  - P3.2: AST Nodes ✅
  - P3.3: English Parser ✅
  - P3.4: Korean Parser ✅
  - P3.5: Evaluator (P3.6~P3.9 통합) ✅
- SELECT with WHERE: 3 tasks (P3.10 - P3.12)
- UPDATE/DELETE with WHERE: 4 tasks (P3.13 - P3.16)
- Integration & Documentation: 4 tasks (P3.17 - P3.20)

**Completed**: 5/16 tasks (31.25%)
- ✅ P3.1: WHERE Keyword Tokenization
- ✅ P3.2: AST Nodes for WHERE Clause
- ✅ P3.3: Parser - WHERE Clause (English)
- ✅ P3.4: Parser - WHERE Clause (Korean)
- ✅ P3.5: WHERE Clause Evaluator (통합: P3.6~P3.9 포함)

**Remaining**: 11/16 tasks

**Estimated Time**: 45-60 hours

---

## Recommended Implementation Order

### ✅ Phase 1: Parsing & Evaluation (완료)
1. **P3.1 → P3.5**: Build WHERE parsing and evaluation infrastructure ✅
   - ✅ P3.1: Tokenizer support for WHERE keywords
   - ✅ P3.2: AST nodes for conditions
   - ✅ P3.3: English parser
   - ✅ P3.4: Korean parser
   - ✅ P3.5: Complete WHERE evaluator (통합)
     - Condition evaluator for comparisons
     - Logical operator support (AND/OR)
     - Type checking
     - Short-circuit evaluation
     - 27+ comprehensive tests

### 🔄 Phase 2: SELECT Integration (진행 예정)
2. **P3.10 → P3.12**: Complete SELECT with WHERE
   - P3.10: Add WHERE to SELECT (기본 통합 완료, 테스트 보강 필요)
   - P3.11: Comprehensive SELECT WHERE integration tests
   - P3.12: SELECT WHERE edge cases

### 🔄 Phase 3: UPDATE/DELETE Integration (진행 예정)
3. **P3.13 → P3.16**: Complete DML support
   - P3.13: Add WHERE to UPDATE (기본 통합 완료, 테스트 보강 필요)
   - P3.14: Add WHERE to DELETE (기본 통합 완료, 테스트 보강 필요)
   - P3.15: Comprehensive UPDATE/DELETE WHERE tests
   - P3.16: UPDATE/DELETE WHERE edge cases

### 🔄 Phase 4: Final Integration (진행 예정)
4. **P3.17 → P3.20**: Polish and document
   - P3.17: REPL support (검증 필요)
   - P3.18: End-to-end integration tests
   - P3.19: Performance tests
   - P3.20: Documentation (P3.1~P3.5 완료)

---

## Phase 3 Completion Checklist

### Core Functionality
- [x] WHERE clause parses correctly (English and Korean) ✅
- [x] All comparison operators work (=, !=, <, >, <=, >=) ✅
- [x] Logical operators work (AND, OR, 그리고, 또는) ✅
- [x] Type checking prevents invalid comparisons ✅
- [x] Short-circuit evaluation implemented ✅

### DML Integration
- [x] SELECT with WHERE filters correctly ✅ (기본 통합 완료)
- [x] UPDATE with WHERE updates only matching rows ✅ (기본 통합 완료)
- [x] DELETE with WHERE deletes only matching rows ✅ (기본 통합 완료)
- [ ] Comprehensive edge case testing for SELECT/UPDATE/DELETE
- [ ] REPL executes WHERE queries (검증 필요)

### Quality & Performance
- [ ] Data persists across restarts (검증 필요)
- [x] No memory leaks (valgrind clean) ✅
- [x] All unit tests pass (68/68 tests) ✅
- [ ] Comprehensive integration tests (100+ tests target)
- [ ] Performance acceptable (10,000+ rows tested)
- [x] Code compiles without warnings ✅

### Documentation
- [x] P3.1~P3.5 documented in Korean ✅
- [ ] P3.10~P3.20 documentation
- [ ] Usage guide complete
- [ ] README updated with WHERE examples

**Current Progress**: 11/18 items (61.1%)

**Phase 3 is complete when the above checklist is satisfied!**

---

## Next Steps After Phase 3

After completing Phase 3, you'll be ready for:
- **Phase 4**: Performance - Index Support
  - CREATE INDEX / DROP INDEX
  - B-tree index implementation
  - Index-based query execution
  - Query optimizer (index selection)
  - PRIMARY KEY automatic indexing
  - WHERE clause optimization with indexes

The WHERE clause implementation in Phase 3 provides the foundation for query optimization with indexes in Phase 4!

---

## Key Learning Objectives

### 1. SQL Parsing
- WHERE clause grammar and syntax
- Recursive descent parsing for expressions
- Abstract Syntax Tree design
- Operator precedence handling

### 2. Expression Evaluation
- Condition evaluation algorithms
- Logical operators (AND/OR with short-circuit)
- Type system and type checking
- Comparison operator semantics

### 3. Query Execution
- Filtering pipeline integration
- Scan-and-filter execution model
- Performance considerations
- Error handling and validation

### 4. Bilingual SQL Support
- Korean WHERE syntax ("인" marker)
- Korean logical operators ("그리고", "또는")
- AST unification across languages
- Internationalization patterns

---

## Technical Highlights

### AST Structure for WHERE
```c
typedef struct ASTNode {
    ASTNodeType type;
    union {
        // ... existing fields ...

        // Condition node: column OP value
        struct {
            struct ASTNode* left_operand;
            TokenType operator;  // =, !=, <, >, <=, >=
            struct ASTNode* right_operand;
        } condition;

        // Logical operator node: condition AND/OR condition
        struct {
            struct ASTNode* left_condition;
            TokenType operator;  // AND, OR
            struct ASTNode* right_condition;
        } logical_op;
    };
} ASTNode;
```

### Evaluator Interface
```c
// Main entry point
bool evaluate_where_clause(ASTNode* where, Row* row, TableSchema* schema);

// Condition evaluation
bool evaluate_condition(ASTNode* condition, Row* row, TableSchema* schema);

// Logical operator evaluation (with short-circuit)
bool evaluate_logical_op(ASTNode* logical_op, Row* row, TableSchema* schema);

// Operand value extraction
Value* get_operand_value(ASTNode* operand, Row* row, TableSchema* schema);
```

### SELECT Integration Example
```c
Status execute_select(Executor* executor, ASTNode* ast) {
    // ... setup cursor ...

    while (cursor_has_next(cursor)) {
        Row* row = cursor_get_row(cursor);

        // WHERE filtering
        if (ast->select.where_clause) {
            if (!evaluate_where_clause(ast->select.where_clause, row, schema)) {
                cursor_advance(cursor);
                continue;  // Skip non-matching row
            }
        }

        // Add to result set
        result_set_add_row(result, row);
        cursor_advance(cursor);
    }

    return STATUS_SUCCESS;
}
```

### Korean WHERE Syntax Examples
```sql
-- English
SELECT * FROM users WHERE age > 20;
SELECT * FROM users WHERE age > 20 AND name = 'Alice';

-- Korean
users에서 age > 20인 모든 컬럼 조회
users에서 age > 20 그리고 name = 'Alice'인 모든 컬럼 조회
```

---

**End of Phase 3 Task Breakdown**
