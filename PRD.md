# MojoDB - 제품 요구사항 문서

**버전**: 0.1.0
**작성자**: mojo
**최종 수정**: 2026-01-06
**목적**: DBMS 내부 학습 / 졸업 프로젝트

---

## 1. 프로젝트 개요

### 1.1 비전
MojoDB는 SQLite에서 영감을 받은 경량 교육용 데이터베이스 관리 시스템(DBMS)입니다. 이 프로젝트는 C 언어로 관계형 데이터베이스를 처음부터 구현함으로써 핵심 DBMS 개념에 대한 실습 경험을 제공하는 것을 목표로 합니다.

### 1.2 목표
- DBMS 내부 아키텍처에 대한 깊은 이해 입증
- B-tree 자료구조를 사용한 동작하는 스토리지 엔진 구현
- SQL 파서와 쿼리 실행기를 처음부터 구축
- 시스템 프로그래밍 기술을 보여주는 실용적인 졸업 프로젝트 생성
- 교육 목적으로 적합한 깔끔하고 잘 문서화된 코드 작성

### 1.3 목표 범위
MojoDB는 다음에 중점을 둔 **확장된 SQL 기능**에 초점을 맞춥니다:
- 스토리지 엔진 기초 (B-tree, 페이징)
- 쿼리 처리 (파싱, 계획, 실행)
- 인덱스 기반 쿼리 최적화
- 기본 관계 연산 (WHERE, JOIN)
- **이중 언어 SQL 지원** (영어 + 한국어 자연어)

### 1.4 이중 언어 SQL 지원 (혁신적 기능)

MojoDB는 교육용 DBMS로서 **영어 SQL과 한국어 자연어 SQL을 모두 지원**합니다. 이는 SQL 입문자가 모국어로 데이터베이스를 학습할 수 있도록 하는 혁신적인 기능입니다.

#### 지원 언어

**1. 영어 SQL (표준 문법)**
```sql
SELECT * FROM users;
SELECT id, name FROM users WHERE age > 20;
INSERT INTO users VALUES (1, 'Alice', 25);
CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);
```

**2. 한국어 자연어 SQL**
```sql
users에서 모든 컬럼 조회
users에서 age > 20인 id, name 조회
users에 (1, 'Alice', 25) 삽입
users 테이블 생성 (id 정수 기본 키, name 문자열)
```

#### 한국어 SQL 문법 규칙

| 영어 SQL | 한국어 SQL | 패턴 |
|---------|-----------|------|
| `SELECT * FROM users` | `users에서 모든 컬럼 조회` | `<테이블>에서 <컬럼목록> 조회` |
| `SELECT id, name FROM users` | `users에서 id, name 조회` | `<테이블>에서 <컬럼목록> 조회` |
| `SELECT * FROM users WHERE age > 20` | `users에서 age > 20인 모든 컬럼 조회` | `<테이블>에서 <조건>인 <컬럼목록> 조회` |
| `INSERT INTO users VALUES (...)` | `users에 (...) 삽입` | `<테이블>에 <값목록> 삽입` |
| `CREATE TABLE users (...)` | `users 테이블 생성 (...)` | `<테이블> 테이블 생성 (<컬럼정의>)` |

#### 키워드 매핑

**조사**: `에서` (FROM), `에` (INTO), `인` (WHERE 구분자)
**동사**: `조회` (SELECT), `삽입` (INSERT), `생성` (CREATE), `삭제` (DROP)
**명사**: `테이블` (TABLE), `컬럼` (COLUMN), `모든`/`전체`/`모두` (ALL/*)
**타입**: `정수` (INTEGER), `문자열` (TEXT)
**제약**: `기본 키`/`주요 키` (PRIMARY KEY), `키` (KEY)

#### 혼용 지원

영어와 한국어 SQL을 하나의 REPL 세션에서 자유롭게 혼용할 수 있습니다:

```sql
CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);
users에 (1, '홍길동') 삽입
SELECT * FROM users;
users에서 모든 컬럼 조회
```

---

## 2. 기능 요구사항

### 2.1 데이터 정의 언어 (DDL)

#### CREATE TABLE

**영어 SQL**:
```sql
CREATE TABLE table_name (
    column1 INTEGER PRIMARY KEY,
    column2 TEXT,
    column3 INTEGER
);
```

**한국어 SQL**:
```sql
table_name 테이블 생성 (
    column1 정수 기본 키,
    column2 문자열,
    column3 정수
)
```

- 기본 데이터 타입을 가진 여러 컬럼 지원
- PRIMARY KEY 제약조건 지원
- 테이블 내 컬럼 이름 고유성 강제

#### DROP TABLE
```sql
DROP TABLE table_name;
```
- 테이블 및 모든 관련 데이터 제거
- 테이블과 연관된 모든 인덱스 제거

#### CREATE INDEX
```sql
CREATE INDEX index_name ON table_name(column_name);
```
- 지정된 컬럼에 B-tree 인덱스 생성
- PRIMARY KEY 컬럼에 대한 인덱스 자동 생성

#### DROP INDEX
```sql
DROP INDEX index_name;
```
- 데이터베이스에서 지정된 인덱스 제거

### 2.2 데이터 조작 언어 (DML)

#### INSERT

**영어 SQL**:
```sql
INSERT INTO table_name VALUES (value1, value2, value3);
INSERT INTO table_name (column1, column3) VALUES (value1, value3);
```

**한국어 SQL**:
```sql
table_name에 (value1, value2, value3) 삽입
```

- 전체 행 삽입 지원
- 컬럼 지정을 통한 부분 컬럼 삽입 지원

#### SELECT

**영어 SQL**:
```sql
SELECT * FROM table_name;
SELECT column1, column2 FROM table_name;
SELECT * FROM table_name WHERE column1 = 100;
SELECT * FROM table_name WHERE column1 > 50 AND column2 = 'text';
```

**한국어 SQL**:
```sql
table_name에서 모든 컬럼 조회
table_name에서 column1, column2 조회
table_name에서 column1 = 100인 모든 컬럼 조회
table_name에서 column1 > 50 AND column2 = 'text'인 모든 컬럼 조회
```

- 컬럼 선택 지원 (와일드카드 및 특정 컬럼)
- 비교 연산자를 사용한 WHERE 절 지원
- 논리 연산자 지원 (AND, OR)

#### UPDATE
```sql
UPDATE table_name SET column1 = value WHERE condition;
```
- WHERE 조건에 맞는 행 업데이트
- 단일 컬럼 업데이트 지원

#### DELETE
```sql
DELETE FROM table_name WHERE condition;
```
- WHERE 조건에 맞는 행 삭제
- 무조건 삭제 지원 (모든 행)

#### JOIN
```sql
SELECT * FROM table1 INNER JOIN table2 ON table1.id = table2.foreign_id;
```
- INNER JOIN 연산 지원
- 조인 조건을 위한 ON 절 지원

### 2.3 쿼리 기능

#### WHERE 절 지원
- **비교 연산자**: `=`, `!=`, `<`, `>`, `<=`, `>=`
- **논리 연산자**: `AND`, `OR`
- **표현식 평가**: 정수 및 텍스트 비교

#### 인덱스 사용
- WHERE 절 최적화를 위한 자동 인덱스 선택
- 동등 및 범위 쿼리 속도 향상을 위한 B-tree 인덱스 사용

### 2.4 데이터 타입

#### INTEGER
- 부호 있는 64비트 정수
- 범위: -9,223,372,036,854,775,808 ~ 9,223,372,036,854,775,807
- 저장 크기: 8바이트

#### TEXT
- 가변 길이 문자열
- 인코딩: UTF-8
- 최대 길이: 값당 4KB

---

## 3. 기술 요구사항

### 3.1 스토리지 엔진

#### B-tree 구현
- **구조**: 효율적인 데이터 저장 및 검색을 위한 다단계 B-tree
- **노드 타입**: 내부 노드 및 리프 노드
- **차수**: 구성 가능 (기본값: 교육적 명확성을 위한 차수 4)
- **연산**: 삽입, 검색, 삭제, 순회
- **균형 조정**: 자동 노드 분할 및 병합

#### 페이징 시스템
- **페이지 크기**: 4KB (4096 바이트) 고정 크기 페이지
- **페이지 타입**:
  - 메타데이터 페이지 (페이지 0)
  - 테이블 리프 페이지
  - 테이블 내부 페이지
  - 인덱스 리프 페이지
  - 인덱스 내부 페이지
- **버퍼 풀**: 자주 접근하는 페이지를 위한 메모리 내 캐시
- **페이지 관리**: 빈 페이지 추적 및 할당

#### 파일 형식
- **단일 파일 데이터베이스**: 모든 데이터를 하나의 `.db` 파일에 저장
- **헤더**: 데이터베이스 메타데이터 (페이지 크기, 페이지 수, 스키마 버전)
- **스키마 저장**: 테이블 및 인덱스 메타데이터
- **데이터 레이아웃**: B-tree 구조화된 데이터 페이지

#### 버퍼 관리
- **캐시 크기**: 구성 가능 (기본값: 메모리 내 100 페이지)
- **제거 정책**: LRU (Least Recently Used)
- **쓰기 전략**: Write-through 또는 주기적 플러시

### 3.2 쿼리 파서 및 실행기

#### SQL 파서
- **토큰화**: SQL 문의 어휘 분석
- **파싱**: 재귀 하강 또는 유사한 파싱 기법
- **AST 생성**: 쿼리 표현을 위한 추상 구문 트리
- **오류 처리**: 구문 오류 감지 및 보고

#### 쿼리 플래너
- **테이블 접근**: 순차 스캔 또는 인덱스 스캔
- **인덱스 선택**: WHERE 절에 적합한 인덱스 선택
- **조인 전략**: 중첩 루프 조인 구현
- **비용 추정**: 계획 선택을 위한 기본 비용 모델

#### 쿼리 실행기
- **실행 엔진**: 쿼리 계획 해석 및 결과 생성
- **결과 집합**: 쿼리 기준에 맞는 행 반환
- **메모리 관리**: 중간 결과의 효율적 처리

### 3.3 명령줄 인터페이스 (CLI/REPL)

#### 대화형 모드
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

#### 기능
- Read-Eval-Print Loop (REPL)
- 여러 줄 구문 지원
- 명령 히스토리
- 메타 명령 (`.tables`, `.schema`, `.exit`)

#### 파일 모드
```bash
./mojodb database.db < script.sql
```
- 파일에서 SQL 실행
- 배치 처리 지원

---

## 4. 비기능 요구사항

### 4.1 성능
- **확장성**: 최소 10,000개 행의 테이블을 효율적으로 처리
- **쿼리 속도**: 작은 테이블에 대한 간단한 SELECT 쿼리가 100ms 미만으로 반환
- **인덱스 성능**: 인덱스 쿼리가 전체 스캔보다 눈에 띄게 빨라야 함

### 4.2 신뢰성
- **데이터 무결성**: 데이터가 디스크에 올바르게 기록되도록 보장
- **정상 종료**: 깔끔한 종료 시 버퍼 플러시
- **오류 복구**: 디스크 I/O 오류를 우아하게 처리

### 4.3 이식성
- **운영체제**: Linux/Unix 시스템에서 컴파일 및 실행
- **컴파일러**: 표준 C99 또는 C11
- **종속성**: 최소한의 외부 종속성 (표준 C 라이브러리만)

### 4.4 코드 품질
- **문서화**: 알고리즘 및 자료구조를 설명하는 명확한 주석
- **모듈성**: 관심사의 명확한 분리 (파서, 실행기, 스토리지)
- **가독성**: 일관된 코딩 스타일, 의미 있는 변수명
- **테스트**: 핵심 구성요소에 대한 단위 테스트

---

## 5. 시스템 아키텍처

### 5.1 컴포넌트 다이어그램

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
│  - 버퍼 풀 관리                                      │
│  - 빈 페이지 추적                                    │
└─────────────────────────────────────────────────────┘
```

### 5.2 데이터 흐름

1. **쿼리 입력**: 사용자가 CLI를 통해 SQL 문 입력
2. **파싱**: 파서가 SQL을 AST로 변환
3. **계획**: 쿼리 플래너가 실행 계획 생성
4. **실행**: 실행기가 스토리지 엔진을 사용하여 계획 처리
5. **스토리지 접근**: B-tree 엔진이 페이저를 통해 데이터 검색/수정
6. **I/O**: 페이저가 디스크에서 페이지 읽기/쓰기
7. **결과 반환**: 결과가 CLI로 전파되어 표시

---

## 6. 구현 단계

### 1단계: 기초 - 페이저 및 B-tree 스토리지 엔진
**목표**: 스토리지 계층 구축

**산출물**:
- 페이지 구조 및 직렬화
- 파일 I/O 연산
- B-tree 구현 (삽입, 검색)
- 기본 버퍼 풀

**성공 기준**:
- B-tree를 사용하여 데이터 저장 및 검색 가능
- 디스크 파일에 데이터 영속화

---

### 2단계: 기본 SQL - 파서 및 CRUD
**목표**: 기본 데이터베이스 연산 활성화

**산출물**:
- SQL 토크나이저 및 파서
- CREATE TABLE, INSERT, SELECT 구현
- 간단한 REPL 인터페이스

**성공 기준**:
- 테이블 생성 및 데이터 삽입 가능
- 간단한 SELECT로 데이터 검색 가능

---

### 3단계: 쿼리 필터링 - WHERE 절
**목표**: 조건부 쿼리 지원 추가

**산출물**:
- WHERE 절 파싱
- 비교 연산자 평가
- 논리 연산자 (AND, OR)
- WHERE를 사용한 DELETE 및 UPDATE

**성공 기준**:
- 쿼리 결과 필터링 가능
- 조건부 행 업데이트/삭제 가능

---

### 4단계: 관계 - JOIN 구현
**목표**: 다중 테이블 쿼리 지원

**산출물**:
- INNER JOIN 파싱
- 중첩 루프 조인 알고리즘
- 다중 테이블 쿼리 실행

**성공 기준**:
- 두 테이블 조인 가능
- 결과가 조인 조건과 올바르게 일치

---

### 5단계: 성능 - 인덱스 지원
**목표**: 쿼리 성능 최적화

**산출물**:
- CREATE INDEX / DROP INDEX
- B-tree 인덱스 구현
- 인덱스 기반 쿼리 실행
- PRIMARY KEY 자동 인덱싱
- **성능 벤치마크 (INDEX 전/후 비교)**

**성공 기준**:
- 인덱스 생성 및 사용 가능
- **성능 벤치마크 통과**:
  - Point Query (WHERE id = N): 최소 **10배** 향상
  - Range Query (WHERE age > X): 최소 **5배** 향상
  - JOIN Query (10K x 10K rows): 최소 **100배** 향상
  - 벤치마크 결과 문서화 완료

#### 성능 측정 계획

**측정 환경**:
- 데이터셋: 10,000 rows (Phase 4 JOIN 테스트와 동일)
- 측정 도구: `clock_gettime()` (nanosecond 정밀도)
- 반복 횟수: 각 쿼리 10회 실행 후 평균값 사용

**측정 시나리오**:

**시나리오 1: WHERE 절 Point Query**
```sql
-- Before INDEX (Phase 4 완료 후 측정)
SELECT * FROM users WHERE id = 5000;
-- 예상: ~5-10ms (O(n) 전체 스캔)

-- After INDEX (Phase 5 완료 후 측정)
CREATE INDEX idx_users_id ON users(id);
SELECT * FROM users WHERE id = 5000;
-- 예상: <1ms (O(log n) B-tree 검색)
-- 목표: 10배 이상 빠름
```

**시나리오 2: WHERE 절 Range Query**
```sql
-- Before INDEX
SELECT * FROM users WHERE age > 25 AND age < 50;
-- 예상: ~10-20ms (O(n) 전체 스캔 + 필터링)

-- After INDEX
CREATE INDEX idx_users_age ON users(age);
SELECT * FROM users WHERE age > 25 AND age < 50;
-- 예상: <2ms (O(log n + k) B-tree 범위 검색)
-- 목표: 5배 이상 빠름
```

**시나리오 3: JOIN 쿼리**
```sql
-- Before INDEX (Phase 4 완료 후 측정)
SELECT users.name, orders.amount
FROM users
INNER JOIN orders ON users.id = orders.user_id;
-- 데이터: users (10,000 rows) x orders (10,000 rows)
-- 예상: 500-1000ms (O(n*m) Nested Loop Join)

-- After INDEX (Phase 5 완료 후 측정)
CREATE INDEX idx_orders_user_id ON orders(user_id);
SELECT users.name, orders.amount
FROM users
INNER JOIN orders ON users.id = orders.user_id;
-- 예상: <10ms (O(n*log m) Index Nested Loop Join)
-- 목표: 100배 이상 빠름
```

**시나리오 4: 복합 인덱스 효과**
```sql
-- Single Column Index
CREATE INDEX idx_name ON users(name);
SELECT * FROM users WHERE name = 'Alice';
-- 측정 기준선

-- Composite Index
CREATE INDEX idx_name_age ON users(name, age);
SELECT * FROM users WHERE name = 'Alice' AND age = 25;
-- 목표: Composite index가 2배 빠름
```

**벤치마크 구현**:
- **파일**: `tests/test_index_performance.c`
- **내용**:
  - Phase 4 완료 후: INDEX 없는 상태 벤치마크 (baseline)
  - Phase 5 완료 후: INDEX 있는 상태 벤치마크
  - 성능 향상 비율 자동 계산 및 assertion
  - 회귀 테스트로 활용

**문서화**:
- **파일**: `docs/phase5/P5.X-Performance-Benchmark.md`
- **내용**:
  - Before/After 비교 표
  - 성능 개선 비율 (예: Point Query 12배, JOIN 150배)
  - 시간 복잡도 분석 (O(n) → O(log n) 검증)
  - 그래프 (데이터 크기 vs 쿼리 시간)

---

### 6단계: 마무리 - 테스트 및 문서화
**목표**: 제출 준비

**산출물**:
- 포괄적인 테스트 스위트
- 사용자 문서 / README
- 코드 문서화
- 성능 벤치마크

**성공 기준**:
- 모든 테스트 통과
- 코드가 잘 문서화됨
- 프로젝트 발표 준비 완료

---

## 7. 명시적으로 범위에서 제외된 항목

다음 기능은 핵심 DBMS 개념에 집중하기 위해 MojoDB v0.1에 **포함되지 않습니다**:

### 7.1 고급 트랜잭션 관리
- ACID 보장
- 다중 버전 동시성 제어 (MVCC)
- 트랜잭션 롤백
- Write-ahead logging (WAL)

### 7.2 고급 SQL 기능
- 서브쿼리
- OUTER JOIN, LEFT/RIGHT JOIN
- 집계 함수 (COUNT, SUM, AVG 등)
- GROUP BY 및 HAVING 절
- ORDER BY 및 LIMIT
- 뷰
- 트리거
- 저장 프로시저

### 7.3 고급 데이터 타입
- REAL / FLOAT / DOUBLE
- BLOB
- DATE / DATETIME / TIMESTAMP
- BOOLEAN
- NULL 처리 (기본 지원 추가 가능)

### 7.4 다중 사용자 기능
- 동시성 제어
- 행 수준 잠금
- 다중 사용자 접근
- 클라이언트-서버 아키텍처
- 네트워크 프로토콜

### 7.5 고급 최적화
- 쿼리 최적화 (기본 인덱스 사용 이상)
- 통계 수집
- 적응형 쿼리 실행
- 조인 순서 최적화

---

## 8. 성공 지표

### 8.1 기능 완성도
- [ ] 모든 DDL 연산이 올바르게 작동
- [ ] 모든 DML 연산이 올바르게 작동
- [ ] WHERE 절이 지정된 모든 연산자 지원
- [ ] INNER JOIN이 두 테이블 쿼리에 대해 작동
- [ ] 인덱스가 쿼리 성능을 측정 가능하게 향상
- [ ] **영어와 한국어 SQL 모두 정상 작동**
- [ ] **영어/한국어 SQL 혼용 사용 가능**

### 8.2 품질 지표
- [ ] 경고 없이 코드 컴파일
- [ ] 메모리 누수 없음 (valgrind로 확인)
- [ ] 엣지 케이스를 우아하게 처리
- [ ] 잘못된 SQL에 대한 명확한 오류 메시지

### 8.3 성능 목표
- [ ] 10,000행 테이블: INSERT 성능이 허용 가능
- [ ] **인덱스 성능 향상**:
  - WHERE Point Query: 최소 10배
  - WHERE Range Query: 최소 5배
  - JOIN Query: 최소 100배
- [ ] 데이터베이스 파일 크기가 합리적 (인덱스 오버헤드 < 50%)

### 8.4 문서화
- [ ] 빌드 및 사용 지침이 포함된 README
- [ ] 아키텍처 문서
- [ ] 복잡한 알고리즘을 설명하는 코드 주석
- [ ] 기능을 보여주는 예제 SQL 스크립트

---

## 9. 위험 및 완화 방안

### 9.1 위험: B-tree 구현 복잡성
**완화 방안**: 간단한 고정 차수 B-tree로 시작, 점진적으로 복잡성 추가, 교과서의 기존 리소스 및 알고리즘 사용

### 9.2 위험: SQL 파서 복잡성
**완화 방안**: 제한된 SQL 구문 지원, 재귀 하강 파싱 사용, 지침을 위한 기존 파서 참조

### 9.3 위험: 시간 제약
**완화 방안**: 단계별 구현으로 부분 완성 가능, 핵심 기능 (1~3단계) 우선순위 지정, 시간이 허락하면 JOIN 및 인덱스 추가

### 9.4 위험: 데이터 손상
**완화 방안**: 신중한 버퍼 관리 구현, 무결성 검사 추가, 다양한 워크로드로 테스트

---

## 10. 참고 자료 및 리소스

### 데이터베이스 이론
- "Database System Concepts" by Silberschatz, Korth, and Sudarshan
- "Database Management Systems" by Ramakrishnan and Gehrke

### B-tree 구현
- "Introduction to Algorithms" by CLRS (B-tree 장)
- SQLite B-tree 문서

### SQL 파싱
- 재귀 하강 파싱 튜토리얼
- 컴파일러 구성 리소스 (Dragon Book)

### SQLite 아키텍처
- SQLite 공식 아키텍처 문서
- "Let's Build a Simple Database" 튜토리얼 시리즈

---

## 부록 A: 사용 예제

### A.1 영어 SQL 예제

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

-- 모든 테이블 표시
.tables

-- 테이블 스키마 표시
.schema users

-- 종료
.exit
```

### A.2 한국어 SQL 예제

```sql
-- 사용자 테이블 생성
users 테이블 생성 (
    id 정수 기본 키,
    name 문자열,
    age 정수
)

-- 데이터 삽입
users에 (1, 'Alice', 25) 삽입
users에 (2, 'Bob', 30) 삽입
users에 (3, 'Charlie', 25) 삽입

-- WHERE 절이 있는 쿼리
users에서 age = 25인 모든 컬럼 조회

-- 다른 테이블 생성
orders 테이블 생성 (
    order_id 정수 기본 키,
    user_id 정수,
    amount 정수
)

-- 주문 삽입
orders에 (101, 1, 50) 삽입
orders에 (102, 2, 75) 삽입

-- 조회 쿼리
users에서 모든 컬럼 조회
users에서 name, age 조회
orders에서 amount > 50인 모든 컬럼 조회

-- 모든 테이블 표시
.tables

-- 테이블 스키마 표시
.schema users

-- 종료
.exit
```

### A.3 혼용 예제 (영어 + 한국어)

```sql
-- 영어로 테이블 생성
CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);

-- 한국어로 데이터 삽입
users에 (1, '홍길동') 삽입
users에 (2, 'Alice') 삽입

-- 영어로 조회
SELECT * FROM users;

-- 한국어로 조회
users에서 모든 컬럼 조회

-- 혼용 사용 가능
CREATE TABLE orders (id INTEGER PRIMARY KEY);
orders에 (1) 삽입
SELECT * FROM orders;
```

---

**PRD 끝**