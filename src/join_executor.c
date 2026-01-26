#include "join_executor.h"
#include "btree.h"
#include "row.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/**
 * P4.5 STUB: JOIN ON 조건 평가
 *
 * 현재는 항상 true를 반환하여 cartesian product를 생성한다.
 * P4.6에서 실제 조건 평가 로직이 구현될 예정.
 */
bool evaluate_join_on_condition(
    ASTNode* on_condition,
    const Row* left_row,
    const TableSchema* left_schema,
    const Row* right_row,
    const TableSchema* right_schema
) {
    // NULL 조건 = cartesian product
    if (!on_condition) {
        return true;
    }

    // P4.5: Stub - 항상 true 반환
    // P4.6: 실제 AST 평가 로직 구현 예정
    (void)left_row;
    (void)left_schema;
    (void)right_row;
    (void)right_schema;

    return true;
}

/**
 * 두 row를 결합한 새 row 생성
 *
 * 왼쪽 테이블의 모든 컬럼 + 오른쪽 테이블의 모든 컬럼을
 * 순서대로 연결한 새 row를 생성한다.
 */
Row* create_joined_row(
    const Row* left_row,
    const TableSchema* left_schema,
    const Row* right_row,
    const TableSchema* right_schema
) {
    if (!left_row || !left_schema || !right_row || !right_schema) {
        return NULL;
    }

    size_t total_columns = left_schema->column_count + right_schema->column_count;
    Row* joined = row_create(total_columns);

    if (!joined) {
        return NULL;
    }

    // 왼쪽 테이블 값 복사 (deep copy)
    for (size_t i = 0; i < left_schema->column_count; i++) {
        Value* val = &left_row->values[i];
        Value* copy;

        if (val->type == TYPE_INTEGER) {
            copy = value_create_integer(val->data.integer_value);
        } else if (val->type == TYPE_TEXT) {
            copy = value_create_text(val->data.text_value);
        } else {
            copy = value_create_integer(0);  // Fallback
        }

        row_set_value(joined, i, copy);
    }

    // 오른쪽 테이블 값 복사 (deep copy)
    size_t offset = left_schema->column_count;
    for (size_t i = 0; i < right_schema->column_count; i++) {
        Value* val = &right_row->values[i];
        Value* copy;

        if (val->type == TYPE_INTEGER) {
            copy = value_create_integer(val->data.integer_value);
        } else if (val->type == TYPE_TEXT) {
            copy = value_create_text(val->data.text_value);
        } else {
            copy = value_create_integer(0);  // Fallback
        }

        row_set_value(joined, offset + i, copy);
    }

    return joined;
}

/**
 * JOIN된 결과의 컬럼명 생성
 *
 * 모든 컬럼에 "tablename.columnname" 형식으로 prefix를 추가한다.
 */
char** create_joined_column_names(
    const TableSchema* left_schema,
    const TableSchema* right_schema,
    size_t* out_count
) {
    if (!left_schema || !right_schema || !out_count) {
        return NULL;
    }

    size_t total = left_schema->column_count + right_schema->column_count;
    *out_count = total;

    char** names = malloc(total * sizeof(char*));
    if (!names) {
        return NULL;
    }

    // 왼쪽 테이블 컬럼명: "tablename.columnname"
    for (size_t i = 0; i < left_schema->column_count; i++) {
        size_t len = strlen(left_schema->table_name) +
                     strlen(left_schema->columns[i].name) + 2;  // "." + null
        names[i] = malloc(len);
        if (names[i]) {
            snprintf(names[i], len, "%s.%s",
                    left_schema->table_name,
                    left_schema->columns[i].name);
        }
    }

    // 오른쪽 테이블 컬럼명: "tablename.columnname"
    size_t offset = left_schema->column_count;
    for (size_t i = 0; i < right_schema->column_count; i++) {
        size_t len = strlen(right_schema->table_name) +
                     strlen(right_schema->columns[i].name) + 2;
        names[offset + i] = malloc(len);
        if (names[offset + i]) {
            snprintf(names[offset + i], len, "%s.%s",
                    right_schema->table_name,
                    right_schema->columns[i].name);
        }
    }

    return names;
}

/**
 * 컬럼명 배열 메모리 해제
 */
void free_column_names(char** names, size_t count) {
    if (!names) {
        return;
    }

    for (size_t i = 0; i < count; i++) {
        free(names[i]);
    }
    free(names);
}

/**
 * Nested Loop Join 알고리즘 실행
 *
 * 알고리즘:
 * 1. 왼쪽 테이블의 각 row에 대해 (outer loop)
 * 2.   오른쪽 테이블의 각 row와 결합 (inner loop)
 * 3.     ON 조건을 평가
 * 4.     조건이 true면 joined row를 결과에 추가
 *
 * 복잡도: O(n × m)
 * - n: 왼쪽 테이블 row 수
 * - m: 오른쪽 테이블 row 수
 */
ResultSet* execute_nested_loop_join(JoinContext* context) {
    if (!context || !context->left_table || !context->right_table || !context->pager) {
        return NULL;
    }

    TableSchema* left_schema = context->left_table->schema;
    TableSchema* right_schema = context->right_table->schema;

    // 1. 조인된 컬럼명 생성
    size_t column_count;
    char** column_names = create_joined_column_names(
        left_schema,
        right_schema,
        &column_count
    );

    if (!column_names) {
        return NULL;
    }

    // 2. ResultSet 생성
    ResultSet* result = result_set_create((const char**)column_names, column_count);
    free_column_names(column_names, column_count);

    if (!result) {
        return NULL;
    }

    // 3. BTree 구조체 준비
    BTree left_btree = {context->pager, context->left_table->root_page};
    BTree right_btree = {context->pager, context->right_table->root_page};

    // 4. 왼쪽 테이블 커서 생성 (outer loop)
    Cursor* left_cursor;
    if (cursor_create(&left_btree, &left_cursor) != 0) {
        result_set_free(result);
        return NULL;
    }

    // 5. OUTER LOOP - 왼쪽 테이블 순회
    while (!cursor_at_end(left_cursor)) {
        // 왼쪽 row 가져오기
        u8* left_payload;
        u32 left_size;
        if (cursor_get_value(left_cursor, &left_payload, &left_size) != 0) {
            cursor_advance(left_cursor);
            continue;
        }

        Row* left_row = row_deserialize(left_payload, left_schema);
        free(left_payload);  // ⚠️ 중요: cursor payload는 즉시 해제

        if (!left_row) {
            cursor_advance(left_cursor);
            continue;
        }

        // 6. 오른쪽 테이블 커서 생성 (inner loop)
        Cursor* right_cursor;
        if (cursor_create(&right_btree, &right_cursor) != 0) {
            row_free(left_row);
            cursor_advance(left_cursor);
            continue;
        }

        // 7. INNER LOOP - 오른쪽 테이블 순회
        while (!cursor_at_end(right_cursor)) {
            // 오른쪽 row 가져오기
            u8* right_payload;
            u32 right_size;
            if (cursor_get_value(right_cursor, &right_payload, &right_size) != 0) {
                cursor_advance(right_cursor);
                continue;
            }

            Row* right_row = row_deserialize(right_payload, right_schema);
            free(right_payload);  // ⚠️ 중요: cursor payload는 즉시 해제

            if (!right_row) {
                cursor_advance(right_cursor);
                continue;
            }

            // 8. ON 조건 평가 (P4.5: stub - 항상 true)
            bool condition_satisfied = evaluate_join_on_condition(
                context->on_condition,
                left_row, left_schema,
                right_row, right_schema
            );

            if (condition_satisfied) {
                // 9. Joined row 생성
                Row* joined_row = create_joined_row(
                    left_row, left_schema,
                    right_row, right_schema
                );

                if (joined_row) {
                    // 10. ResultSet에 추가
                    result_set_add_row(result, joined_row->values);
                    row_free(joined_row);
                }
            }

            row_free(right_row);
            cursor_advance(right_cursor);
        }

        // Inner loop 종료 - 오른쪽 커서 닫기
        cursor_close(right_cursor);

        row_free(left_row);
        cursor_advance(left_cursor);
    }

    // 11. Outer loop 종료 - 왼쪽 커서 닫기
    cursor_close(left_cursor);

    return result;
}
