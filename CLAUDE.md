# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

MojoDB is a lightweight, educational DBMS inspired by SQLite, implemented in C for learning database internals and as a graduation project. The project implements core DBMS concepts including a storage engine with B-tree data structures, SQL parser, and query executor.

**Language**: C (C99/C11)
**Target Platform**: Linux/Unix systems
**Compile Flags**: `-Wall -Wextra -std=c11`

## Architecture

MojoDB follows a layered architecture with clear separation of concerns:

```
CLI/REPL Layer
    ↓
SQL Parser Layer (Tokenizer, Parser, AST)
    ↓
Query Executor Layer (Planner, Execution Engine)
    ↓
Index Manager Layer
    ↓
B-tree Engine Layer (Insert, Search, Delete, Cursor)
    ↓
Pager Layer (Page I/O, Buffer Pool, Free Page Tracking)
```

### Data Flow
Query Input → Parsing (SQL to AST) → Planning (Execution Plan) → Execution (Using Storage Engine) → B-tree Access (Via Pager) → Disk I/O → Results

### Key Technical Specifications

**Storage Layer**:
- Fixed page size: 4KB (4096 bytes)
- Page types: Metadata (page 0), Table leaf, Table internal, Index leaf, Index internal
- B-tree order: 4 (configurable)
- Buffer pool: 100 pages default with LRU eviction
- Single-file database format (.db files)

**Data Types**:
- INTEGER: Signed 64-bit integers (8 bytes)
- TEXT: Variable-length UTF-8 strings (max 4KB)

**Supported SQL**:
- DDL: CREATE TABLE, DROP TABLE, CREATE INDEX, DROP INDEX
- DML: INSERT, SELECT, UPDATE, DELETE
- WHERE clause: =, !=, <, >, <=, >= with AND, OR
- JOIN: INNER JOIN only

## Directory Structure

```
mojodb/
├── src/           # Source files (.c)
├── include/       # Header files (.h)
├── tests/         # Test files
├── build/         # Compiled objects (generated)
├── tasks/         # Implementation task breakdowns
└── PRD.md         # Product Requirements Document
```

## Implementation Phases

The project is divided into 6 phases (see PRD.md for details):

1. **Phase 1**: Pager and B-tree Storage Engine (foundation)
2. **Phase 2**: SQL parser and basic CRUD
3. **Phase 3**: WHERE clause and query filtering
4. **Phase 4**: Index support
5. **Phase 5**: JOIN implementation
6. **Phase 6**: Testing and documentation

**Current Status**: Project is in initial setup phase. See `tasks/phase1.md` for detailed task breakdown.

## Build Commands

**Note**: Build system not yet implemented. Expected commands based on Phase 1 planning:

```bash
make              # Build the project
make clean        # Remove build artifacts
make test         # Run all tests
make valgrind     # Run tests with valgrind for memory leak detection
make debug        # Build with debug symbols
make release      # Build optimized release version
```

## Testing

Expected test structure:
- Unit tests for each layer (pager, buffer pool, B-tree)
- Integration tests for persistence
- Memory leak testing with valgrind (zero leaks required)
- Test files in `tests/` directory

## Key Implementation Constraints

**What's Included**:
- Basic B-tree operations (insert, search, delete with automatic balancing)
- Page-based storage with buffer pool caching
- Sequential and index-based scans via cursor abstraction
- Simple query execution (no complex optimization)

**Explicitly Out of Scope**:
- ACID transactions and concurrency control
- Advanced data types (BLOB, REAL, DATE, NULL handling)
- Subqueries, aggregate functions, GROUP BY, ORDER BY, LIMIT
- Outer joins, views, triggers, stored procedures
- Multi-user access and network protocol
- Advanced query optimization beyond basic index usage

## Development Guidelines

**Memory Management**:
- Must pass valgrind with zero leaks
- All allocated memory must be properly freed
- Buffer pool manages page lifecycle

**Code Quality Requirements**:
- Compiles without warnings
- Well-documented code explaining algorithms and data structures
- Meaningful variable names
- Modular design with clear separation of layers

**B-tree Invariants to Maintain**:
- All leaf nodes at same depth
- Nodes between ⌈order/2⌉ and order keys (except root)
- Keys in sorted order within nodes
- Parent keys correctly separate child ranges

## File Organization

**Expected header files** (Phase 1):
- `include/common.h` - Common types, constants (PAGE_SIZE=4096), status codes
- `include/pager.h` - Page structure, pager interface
- `include/buffer_pool.h` - Buffer pool with LRU eviction
- `include/btree.h` - B-tree node structures, operations, cursor

**Expected source files** (Phase 1):
- `src/pager.c` - Page I/O, free page management
- `src/buffer_pool.c` - In-memory page cache
- `src/btree.c` - B-tree implementation with splitting/balancing
- `src/demo_phase1.c` - Demo program for Phase 1 features
