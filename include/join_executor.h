#ifndef JOIN_EXECUTOR_H
#define JOIN_EXECUTOR_H

#include "catalog.h"
#include "pager.h"
#include "executor.h"
#include "ast.h"
#include "row.h"
#include "schema.h"

/**
 * JOIN 실행 전략 타입
 */
typedef enum {
    JOIN_STRATEGY_NESTED_LOOP,      // Baseline: Full scan O(n×m)
    JOIN_STRATEGY_INDEX_NLJ,        // Index Nested Loop Join O(n×log m)
} JoinStrategy;

/**
 * JOIN 실행 계획 (P5.5: Index NLJ 최적화용)
 *
 * ON 절을 분석하여 인덱스 사용 가능 여부를 결정한다.
 */
typedef struct {
    JoinStrategy strategy;          // 실행 전략
    bool use_index;                 // 인덱스 사용 여부
    IndexEntry* right_index;        // 오른쪽 테이블 인덱스 (NULL이면 미사용)
    char* left_column;              // 왼쪽 테이블 조인 컬럼명
    char* right_column;             // 오른쪽 테이블 조인 컬럼명
    bool is_equality_join;          // = 연산자 사용 여부
} JoinPlan;

/**
 * JOIN 실행을 위한 컨텍스트 구조체
 *
 * Nested loop join 알고리즘 실행에 필요한 모든 정보를 담는다.
 */
typedef struct {
    TableEntry* left_table;      // 왼쪽 테이블 (outer loop)
    TableEntry* right_table;     // 오른쪽 테이블 (inner loop)
    ASTNode* on_condition;       // ON 절 조건 (NULL이면 cartesian product)
    Catalog* catalog;            // 카탈로그 (테이블 조회용)
    Pager* pager;                // 페이저 (BTree 접근용)
} JoinContext;

/**
 * Nested loop join 알고리즘으로 JOIN 실행
 *
 * O(n×m) 복잡도로 두 테이블을 조인한다:
 * - 왼쪽 테이블의 각 row에 대해 (outer loop)
 * - 오른쪽 테이블의 모든 row를 순회 (inner loop)
 * - ON 조건을 만족하는 row pair를 결과에 추가
 *
 * @param context JOIN 실행 컨텍스트
 * @return 조인된 ResultSet (호출자가 free 해야 함), 실패 시 NULL
 */
ResultSet* execute_nested_loop_join(JoinContext* context);

/**
 * P5.5: ON 절을 분석하여 최적 JOIN 전략 결정
 *
 * 인덱스 사용 가능 여부를 판단하고 실행 계획을 반환한다.
 * Equality join + 오른쪽 테이블에 인덱스가 있으면 Index NLJ 사용.
 *
 * @param on_clause     ON 절 AST 노드
 * @param left_table    왼쪽 테이블 엔트리
 * @param right_table   오른쪽 테이블 엔트리
 * @param catalog       카탈로그 (인덱스 검색용)
 * @return              JOIN 실행 계획
 */
JoinPlan analyze_join_for_index(ASTNode* on_clause,
                                TableEntry* left_table,
                                TableEntry* right_table,
                                Catalog* catalog);

/**
 * P5.5: Index Nested Loop Join 실행
 *
 * 인덱스를 활용하여 O(n×log m) 복잡도로 JOIN을 수행한다.
 * 왼쪽 테이블을 스캔하며 각 row에 대해 오른쪽 테이블 인덱스를 조회.
 *
 * @param ctx           JOIN 컨텍스트
 * @param plan          JOIN 계획 (INDEX_NLJ 전략)
 * @return              조인된 ResultSet, 실패 시 NULL
 */
ResultSet* execute_index_nested_loop_join(JoinContext* ctx, JoinPlan* plan);

/**
 * JOIN ON 조건 평가 (P4.5: STUB 구현)
 *
 * P4.5: 항상 true 반환 (cartesian product 테스트용)
 * P4.6: 실제 조건 평가 구현 예정
 *
 * @param on_condition ON 절 AST 노드 (NULL이면 true 반환)
 * @param left_row 왼쪽 테이블 row
 * @param left_schema 왼쪽 테이블 스키마
 * @param right_row 오른쪽 테이블 row
 * @param right_schema 오른쪽 테이블 스키마
 * @return 조건 만족 여부 (P4.5에서는 항상 true)
 */
bool evaluate_join_on_condition(
    ASTNode* on_condition,
    const Row* left_row,
    const TableSchema* left_schema,
    const Row* right_row,
    const TableSchema* right_schema
);

/**
 * 두 row를 결합한 새 row 생성 (P4.5: 단순 연결)
 *
 * P4.5: left + right 값을 단순 연결
 * P4.7: projection, 중복 컬럼 처리 추가 예정
 *
 * @param left_row 왼쪽 row
 * @param left_schema 왼쪽 스키마
 * @param right_row 오른쪽 row
 * @param right_schema 오른쪽 스키마
 * @return 새로 생성된 joined row (호출자가 free 해야 함)
 */
Row* create_joined_row(
    const Row* left_row,
    const TableSchema* left_schema,
    const Row* right_row,
    const TableSchema* right_schema
);

/**
 * JOIN된 결과의 컬럼명 생성 (P4.5: table.column 형식)
 *
 * P4.5: 모든 컬럼에 테이블명 prefix 추가
 * P4.7: 중복 처리 로직 추가 예정
 *
 * @param left_schema 왼쪽 테이블 스키마
 * @param right_schema 오른쪽 테이블 스키마
 * @param out_count 총 컬럼 개수 출력
 * @return 컬럼명 배열 (각 원소는 malloc되어 있음, 호출자가 free 해야 함)
 */
char** create_joined_column_names(
    const TableSchema* left_schema,
    const TableSchema* right_schema,
    size_t* out_count
);

/**
 * 생성된 컬럼명 배열 메모리 해제
 *
 * @param names 컬럼명 배열
 * @param count 컬럼 개수
 */
void free_column_names(char** names, size_t count);

/**
 * P4.7: Resolve column name to index in joined columns array
 *
 * Supports both qualified ("table.column") and unqualified ("column") references.
 * For unqualified columns, uses left-precedence (tries left table first).
 *
 * @param column_name Column to find (qualified or unqualified)
 * @param joined_columns Array of qualified column names ["table.column", ...]
 * @param column_count Size of joined_columns array
 * @param left_schema Left table schema (for unqualified resolution)
 * @param right_schema Right table schema (for unqualified resolution)
 * @return Column index if found, -1 otherwise
 */
int resolve_join_column_index(
    const char* column_name,
    char** joined_columns,
    size_t column_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
);

/**
 * P4.7: Apply column projection to JOIN result
 *
 * Filters full JOIN result to only include requested columns.
 * Creates a new ResultSet with deep-copied values.
 *
 * @param full_result Full JOIN result (all columns)
 * @param requested_columns Array of column names to include (NULL = SELECT *)
 * @param requested_count Number of requested columns (0 = SELECT *)
 * @param left_schema Left table schema (for column resolution)
 * @param right_schema Right table schema (for column resolution)
 * @return New ResultSet with only requested columns, or NULL on error
 */
ResultSet* apply_column_projection(
    ResultSet* full_result,
    char** requested_columns,
    size_t requested_count,
    const TableSchema* left_schema,
    const TableSchema* right_schema
);

/**
 * P4.8: Filter JOIN result by WHERE clause
 *
 * Applies WHERE clause filtering to a JOIN result.
 * Evaluates each row against the WHERE condition and includes only matching rows.
 * Supports both qualified ("table.column") and unqualified ("column") references.
 *
 * @param joined_result Full JOIN result to filter
 * @param where_expr WHERE clause AST node (NULL = no filtering, returns clone)
 * @param left_schema Left table schema (for column resolution)
 * @param right_schema Right table schema (for column resolution)
 * @return New ResultSet with filtered rows, or NULL on error
 */
ResultSet* filter_join_result_where(
    ResultSet* joined_result,
    ASTNode* where_expr,
    const TableSchema* left_schema,
    const TableSchema* right_schema
);

#endif // JOIN_EXECUTOR_H
