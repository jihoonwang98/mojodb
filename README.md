# MojoDB

**버전**: 0.1.0
**SQLite에서 영감을 받은 경량 교육용 데이터베이스 관리 시스템**

## 개요

MojoDB는 C 언어로 처음부터 구축된 실습 중심 DBMS 구현 프로젝트입니다. 이 프로젝트는 스토리지 엔진, B-tree 자료구조, SQL 파싱, 쿼리 실행을 포함한 핵심 데이터베이스 내부 구조를 보여줍니다.

### 목표

- DBMS 내부 아키텍처에 대한 깊은 이해 입증
- B-tree 자료구조를 사용한 동작하는 스토리지 엔진 구현
- SQL 파서와 쿼리 실행기를 처음부터 구축
- 교육 목적으로 적합한 깔끔하고 잘 문서화된 코드 작성

## 기능

### 지원하는 SQL 연산

#### 데이터 정의 언어 (DDL)
- `CREATE TABLE` - INTEGER 및 TEXT 컬럼으로 테이블 정의
- `DROP TABLE` - 테이블 및 관련 데이터 제거
- `CREATE INDEX` - 쿼리 최적화를 위한 B-tree 인덱스 구축
- `DROP INDEX` - 인덱스 제거

#### 데이터 조작 언어 (DML)
- `INSERT` - 테이블에 행 추가 (전체 또는 부분 컬럼 삽입)
- `SELECT` - 컬럼 선택 및 필터링을 통한 데이터 쿼리
- `UPDATE` - 기존 행 수정
- `DELETE` - 행 제거
- `JOIN` - 다중 테이블 쿼리를 위한 INNER JOIN 지원

#### 쿼리 기능
- **WHERE 절**: 비교 연산자 (`=`, `!=`, `<`, `>`, `<=`, `>=`)
- **논리 연산자**: `AND`, `OR`
- **인덱스 최적화**: 쿼리 성능을 위한 자동 인덱스 선택

### 데이터 타입

- **INTEGER**: 64비트 부호 있는 정수
- **TEXT**: UTF-8 가변 길이 문자열 (최대 4KB)

## 아키텍처

MojoDB는 계층형 아키텍처를 따릅니다:

```
┌─────────────────────────────────────────────────────┐
│                   CLI/REPL 계층                     │
│  - 사용자 입력 처리                                  │
│  - 결과 포맷팅 및 표시                               │
└─────────────────┬───────────────────────────────────┘
                  │
┌─────────────────▼───────────────────────────────────┐
│                  SQL 파서 계층                      │
│  - 토크나이저 (어휘 분석기)                          │
│  - 파서 (구문 분석)                                  │
│  - AST 생성기                                       │
└─────────────────┬───────────────────────────────────┘
                  │
┌─────────────────▼───────────────────────────────────┐
│                쿼리 실행기 계층                      │
│  - 쿼리 플래너                                       │
│  - 실행 엔진                                         │
│  - 결과 집합 빌더                                    │
└─────────────────┬───────────────────────────────────┘
                  │
┌─────────────────▼───────────────────────────────────┐
│               인덱스 관리자 계층                     │
│  - 인덱스 생성 및 삭제                               │
│  - 인덱스 조회 및 순회                               │
│  - 쿼리 최적화                                       │
└─────────────────┬───────────────────────────────────┘
                  │
┌─────────────────▼───────────────────────────────────┐
│                B-tree 엔진 계층                     │
│  - B-tree 연산 (삽입, 검색, 삭제)                    │
│  - 노드 관리 및 균형 조정                            │
│  - 커서 추상화                                       │
└─────────────────┬───────────────────────────────────┘
                  │
┌─────────────────▼───────────────────────────────────┐
│                   페이저 계층                        │
│  - 페이지 I/O (읽기/쓰기)                            │
│  - 버퍼 풀 관리 (LRU)                                │
│  - 빈 페이지 추적                                    │
└─────────────────────────────────────────────────────┘
```

### 스토리지 엔진

- **B-tree 자료구조**: 효율적인 저장 및 검색
- **페이징 시스템**: 4KB 고정 크기 페이지
- **버퍼 풀**: LRU 캐시 (기본 100 페이지)
- **단일 파일 데이터베이스**: 모든 데이터가 하나의 `.db` 파일에 저장

## 프로젝트 구조

```
mojodb/
├── src/           # 소스 파일 (.c)
├── include/       # 헤더 파일 (.h)
├── tests/         # 테스트 파일
├── build/         # 컴파일된 객체 파일 (생성됨)
├── tasks/         # 단계별 작업 분석
├── PRD.md         # 제품 요구사항 문서
└── README.md      # 이 파일
```

## 빌드 및 실행

### 사전 요구사항

- C 컴파일러 (GCC 또는 Clang)
- Make
- Valgrind (메모리 누수 테스트용)
- Linux/Unix 환경

### 빌드 명령

```bash
make              # 프로젝트 빌드
make test         # 모든 테스트 실행
make valgrind     # 메모리 누수 감지
make clean        # 빌드 산출물 제거
```

### 컴파일 플래그

- `-Wall -Wextra` - 모든 경고 활성화
- `-std=c11` - C11 표준

## 사용 예제

```sql
-- 사용자 테이블 생성
CREATE TABLE users (
    id INTEGER PRIMARY KEY,
    name TEXT,
    age INTEGER
);

-- age에 인덱스 생성
CREATE INDEX idx_age ON users(age);

-- 데이터 삽입
INSERT INTO users VALUES (1, 'Alice', 25);
INSERT INTO users VALUES (2, 'Bob', 30);
INSERT INTO users VALUES (3, 'Charlie', 25);

-- WHERE 절이 있는 쿼리
SELECT * FROM users WHERE age = 25;

-- 다른 테이블 생성
CREATE TABLE orders (
    order_id INTEGER PRIMARY KEY,
    user_id INTEGER,
    amount INTEGER
);

-- 주문 삽입
INSERT INTO orders VALUES (101, 1, 50);
INSERT INTO orders VALUES (102, 2, 75);

-- JOIN 쿼리
SELECT users.name, orders.amount
FROM users
INNER JOIN orders ON users.id = orders.user_id;

-- 데이터 업데이트
UPDATE users SET age = 26 WHERE name = 'Alice';

-- 데이터 삭제
DELETE FROM orders WHERE amount < 60;

-- 메타 명령
.tables          # 모든 테이블 표시
.schema users    # 테이블 스키마 표시
.exit            # MojoDB 종료
```

## 개발 로드맵

### 1단계: 스토리지 계층 ✓ (진행 중)
- 페이지 구조 및 직렬화
- 파일 I/O 연산
- B-tree 구현 (삽입, 검색)
- LRU 제거 정책이 있는 버퍼 풀

### 2단계: 기본 SQL
- SQL 토크나이저 및 파서
- CREATE TABLE, INSERT, SELECT
- 간단한 REPL 인터페이스

### 3단계: 쿼리 필터링
- WHERE 절 파싱
- 비교 및 논리 연산자
- WHERE를 사용한 DELETE 및 UPDATE

### 4단계: 성능
- CREATE/DROP INDEX
- 인덱스 기반 쿼리 실행
- PRIMARY KEY 자동 인덱싱

### 5단계: 관계
- INNER JOIN 파싱
- 중첩 루프 조인 알고리즘
- 다중 테이블 쿼리

### 6단계: 마무리
- 포괄적인 테스트 스위트
- 성능 벤치마크
- 문서화

## 현재 상태

**1단계 (스토리지 계층)**가 현재 다음 구성요소와 함께 개발 중입니다:

- **페이저**: 페이지 I/O, 버퍼 풀 관리, 빈 페이지 추적
- **B-tree 엔진**: 노드 구조, 삽입, 검색, 분할, 커서 추상화
- **테스트**: 페이저, 버퍼 풀, B-tree 연산에 대한 단위 테스트

자세한 작업 분석은 `tasks/phase1.md`를 참조하세요.

## 개발 가이드라인

- **메모리 안정성**: valgrind 검사를 누수 없이 통과해야 함
- **코드 품질**: 경고 없이 컴파일, 모듈형 설계
- **테스트**: 각 계층에 대한 단위 테스트, 영속성을 위한 통합 테스트
- **문서화**: 복잡한 알고리즘 및 자료구조에 주석 추가

## 기술적 제약사항

### 포함된 기능
- 기본 DDL/DML 연산
- B-tree 인덱스
- INNER JOIN
- INTEGER 및 TEXT 데이터 타입

### 명시적으로 범위에서 제외된 항목
- ACID 트랜잭션 및 WAL
- 고급 SQL (서브쿼리, 집계, GROUP BY, ORDER BY)
- 추가 데이터 타입 (REAL, BLOB, DATE)
- 동시성 제어 및 다중 사용자 접근
- 고급 쿼리 최적화

전체 기술 사양은 `PRD.md`를 참조하세요.

## 참고 자료

- **Database System Concepts** by Silberschatz, Korth, and Sudarshan
- **Introduction to Algorithms** (CLRS) - B-tree 장
- SQLite 아키텍처 문서
- "Let's Build a Simple Database" 튜토리얼 시리즈

## 라이선스

교육 프로젝트 - 기관 가이드라인 참조.

---

**작성자**: mojo
**최종 수정**: 2026-01-06