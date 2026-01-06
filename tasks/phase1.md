# Phase 1: Pager and B-tree Storage Engine - Task Breakdown

**Phase Goal**: Build the storage layer foundation for MojoDB

**Deliverables**:
- Page structure and serialization
- File I/O operations
- B-tree implementation (insert, search)
- Basic buffer pool

**Success Criteria**:
- Can store and retrieve data using B-tree
- Persist data to disk file

---

## Task Category 1: Project Setup & Infrastructure

### Task P1.1: Project Directory Structure
**Description**: Set up the basic directory structure for the MojoDB project.

**Implementation Details**:
- Create `src/` directory for source files
- Create `include/` directory for header files
- Create `tests/` directory for test files
- Create `build/` directory for compiled objects

**Files to Create**:
- Directory structure only

**Dependencies**: None

**Acceptance Criteria**:
- [ ] All directories exist and are properly organized
- [ ] Project follows standard C project layout

**Complexity**: Simple

---

### Task P1.2: Common Types and Constants Header
**Description**: Define common data types, constants, and enums used throughout the project.

**Implementation Details**:
- Create `include/common.h`
- Define page size constant (4096 bytes)
- Define data types (INTEGER, TEXT enum)
- Define status codes and error enums
- Define basic type aliases (uint8_t, uint32_t, etc.)

**Files to Create**:
- `include/common.h`

**Dependencies**: P1.1

**Acceptance Criteria**:
- [ ] PAGE_SIZE defined as 4096
- [ ] Status codes defined (SUCCESS, ERROR, etc.)
- [ ] Standard integer types aliased for clarity
- [ ] Header compiles without errors

**Complexity**: Simple

---

### Task P1.3: Build System (Makefile)
**Description**: Create a Makefile to compile the project.

**Implementation Details**:
- Support compilation of all source files
- Create debug and release targets
- Include flags: `-Wall -Wextra -std=c11`
- Support clean target
- Support test target (for later)

**Files to Create**:
- `Makefile`

**Dependencies**: P1.1, P1.2

**Acceptance Criteria**:
- [ ] `make` compiles the project
- [ ] `make clean` removes build artifacts
- [ ] Compiler warnings are treated as errors
- [ ] Debug symbols included in debug build

**Complexity**: Simple

---

## Task Category 2: Pager Layer

### Task P1.4: Page Structure Definition
**Description**: Define the page structure and page types.

**Implementation Details**:
- Create `include/pager.h`
- Define Page struct (4KB fixed size)
- Define PageType enum (METADATA, TABLE_LEAF, TABLE_INTERNAL)
- Define page header structure (type, page_num, flags, etc.)
- Define metadata page format (header info)

**Files to Create**:
- `include/pager.h`

**Dependencies**: P1.2

**Acceptance Criteria**:
- [ ] Page struct is exactly 4096 bytes
- [ ] Page header includes type, page number, cell count
- [ ] Metadata page can store db info (page count, schema version)
- [ ] All structures are properly aligned

**Complexity**: Medium

---

### Task P1.5: Pager Initialization and Database File Operations
**Description**: Implement functions to open/close database files and initialize the pager.

**Implementation Details**:
- Create `src/pager.c`
- Implement `pager_open(filename)` - opens/creates .db file
- Implement `pager_close(pager)` - closes file and flushes
- Initialize file with metadata page (page 0) if new
- Store file descriptor and page count

**Files to Create**:
- `src/pager.c`

**Dependencies**: P1.4

**Acceptance Criteria**:
- [ ] Can create new .db file with metadata page
- [ ] Can open existing .db file
- [ ] File descriptor properly managed
- [ ] Metadata page initialized with correct values
- [ ] No file descriptor leaks

**Complexity**: Medium

---

### Task P1.6: Page Read/Write Operations
**Description**: Implement low-level page I/O functions.

**Implementation Details**:
- Implement `pager_read_page(pager, page_num)` - reads page from disk
- Implement `pager_write_page(pager, page_num, page)` - writes page to disk
- Use `lseek()` to position to correct page
- Use `read()`/`write()` for I/O
- Handle partial reads/writes
- Error handling for I/O failures

**Files to Create**:
- Update `src/pager.c`

**Dependencies**: P1.5

**Acceptance Criteria**:
- [ ] Can read page at any valid page number
- [ ] Can write page to any position
- [ ] Handles EOF correctly when reading beyond file
- [ ] Returns appropriate error codes
- [ ] Validates page numbers

**Complexity**: Medium

---

### Task P1.7: Free Page Tracking
**Description**: Implement free page list management.

**Implementation Details**:
- Add free page list to metadata page
- Implement `pager_allocate_page()` - returns next free page number
- Implement `pager_free_page(page_num)` - marks page as free
- Use simple freelist (linked list via page numbers)
- Update metadata page when allocating/freeing

**Files to Create**:
- Update `src/pager.c`
- Update `include/pager.h`

**Dependencies**: P1.6

**Acceptance Criteria**:
- [ ] New pages allocated sequentially if no free pages
- [ ] Free pages are reused before extending file
- [ ] Free list persisted in metadata page
- [ ] No page number leaks

**Complexity**: Medium

---

### Task P1.8: Buffer Pool Implementation
**Description**: Implement in-memory page cache with LRU eviction.

**Implementation Details**:
- Create buffer pool structure (array of cached pages)
- Default size: 100 pages
- Implement `buffer_pool_init()`
- Implement `buffer_pool_get_page(page_num)` - returns cached or loads from disk
- Implement LRU eviction policy using linked list
- Track dirty pages (modified but not written)
- Implement `buffer_pool_flush()` - write all dirty pages

**Files to Create**:
- `include/buffer_pool.h`
- `src/buffer_pool.c`

**Dependencies**: P1.6

**Acceptance Criteria**:
- [ ] Cache hits avoid disk reads
- [ ] LRU eviction works correctly
- [ ] Dirty pages written before eviction
- [ ] All pages flushed on close
- [ ] No memory leaks in cache management

**Complexity**: Complex

---

### Task P1.9: Integrate Buffer Pool with Pager
**Description**: Modify pager to use buffer pool instead of direct I/O.

**Implementation Details**:
- Update `pager_read_page()` to use buffer pool
- Update `pager_write_page()` to mark pages dirty
- Update `pager_close()` to flush buffer pool
- Ensure all page access goes through buffer pool

**Files to Create**:
- Update `src/pager.c`

**Dependencies**: P1.8

**Acceptance Criteria**:
- [ ] All page reads/writes use buffer pool
- [ ] Buffer pool properly flushed on close
- [ ] Performance improved for repeated page access

**Complexity**: Medium

---

## Task Category 3: B-tree Engine

### Task P1.10: B-tree Node Structure Definition
**Description**: Define B-tree node structures for internal and leaf nodes.

**Implementation Details**:
- Create `include/btree.h`
- Define BTreeNode structure
- Define leaf node format (cells with key-value pairs)
- Define internal node format (cells with key-child pointers)
- Define cell structure
- B-tree order: 4 (configurable constant)
- Max keys per node derived from order

**Files to Create**:
- `include/btree.h`

**Dependencies**: P1.4

**Acceptance Criteria**:
- [ ] Node structure fits within page size (4KB)
- [ ] Clear distinction between leaf and internal nodes
- [ ] Cell structure supports INTEGER keys
- [ ] Maximum keys per node properly calculated

**Complexity**: Medium

---

### Task P1.11: B-tree Initialization
**Description**: Create functions to initialize a new B-tree.

**Implementation Details**:
- Create `src/btree.c`
- Implement `btree_init()` - creates root node
- Root starts as empty leaf node
- Allocate first page for root
- Initialize node metadata (is_leaf, num_keys, parent)

**Files to Create**:
- `src/btree.c`

**Dependencies**: P1.10, P1.7

**Acceptance Criteria**:
- [ ] New B-tree has valid root node
- [ ] Root is initially a leaf node
- [ ] Root page number tracked
- [ ] Node properly formatted in page

**Complexity**: Simple

---

### Task P1.12: B-tree Search Operation
**Description**: Implement search/lookup in B-tree.

**Implementation Details**:
- Implement `btree_search(root, key)` - returns value for key or NULL
- Binary search within node for key
- Follow child pointers in internal nodes
- Return value from leaf node if key exists

**Files to Create**:
- Update `src/btree.c`

**Dependencies**: P1.11, P1.9

**Acceptance Criteria**:
- [ ] Can find existing keys
- [ ] Returns NULL for non-existent keys
- [ ] Correctly traverses internal nodes
- [ ] Binary search works correctly

**Complexity**: Medium

---

### Task P1.13: B-tree Insertion - Leaf Node (No Split)
**Description**: Implement basic insertion into leaf nodes without handling splits.

**Implementation Details**:
- Implement `btree_insert(root, key, value)` - simple version
- Find correct leaf node for key
- Insert key-value pair in sorted order
- Only handle case where node has space
- Return error if node is full (splitting in next task)

**Files to Create**:
- Update `src/btree.c`

**Dependencies**: P1.12

**Acceptance Criteria**:
- [ ] Can insert into non-full leaf node
- [ ] Keys remain sorted after insertion
- [ ] Duplicate key handling defined
- [ ] Returns error when node full

**Complexity**: Medium

---

### Task P1.14: B-tree Node Splitting
**Description**: Implement node splitting when nodes become full.

**Implementation Details**:
- Implement `btree_split_leaf(node)` - splits full leaf node
- Implement `btree_split_internal(node)` - splits full internal node
- Distribute keys evenly between nodes
- Create new node for right half
- Push middle key up to parent
- Handle root split (increases tree height)

**Files to Create**:
- Update `src/btree.c`

**Dependencies**: P1.13, P1.7

**Acceptance Criteria**:
- [ ] Full nodes split correctly
- [ ] Keys properly distributed
- [ ] Parent updated with new key/child
- [ ] Root split creates new root
- [ ] Tree remains balanced

**Complexity**: Complex

---

### Task P1.15: B-tree Insertion - Complete Implementation
**Description**: Integrate splitting with insertion to handle all cases.

**Implementation Details**:
- Update `btree_insert()` to handle splits
- Propagate splits up the tree if needed
- Handle cascading splits to root
- Verify tree properties maintained

**Files to Create**:
- Update `src/btree.c`

**Dependencies**: P1.14

**Acceptance Criteria**:
- [ ] Can insert into full nodes (triggers split)
- [ ] Multiple levels of splits work
- [ ] Tree height increases correctly
- [ ] All B-tree invariants maintained

**Complexity**: Complex

---

### Task P1.16: B-tree Cursor Abstraction
**Description**: Implement cursor for traversing B-tree.

**Implementation Details**:
- Define Cursor structure (current node, cell index)
- Implement `cursor_init(btree)` - points to start
- Implement `cursor_advance(cursor)` - move to next key
- Implement `cursor_get_key(cursor)` and `cursor_get_value(cursor)`
- Support sequential scanning of all keys

**Files to Create**:
- Update `include/btree.h`
- Update `src/btree.c`

**Dependencies**: P1.12

**Acceptance Criteria**:
- [ ] Cursor can traverse entire tree
- [ ] Keys returned in sorted order
- [ ] Handles empty tree
- [ ] Can iterate through multiple nodes

**Complexity**: Medium

---

## Task Category 4: Integration & Testing

### Task P1.17: Pager Unit Tests
**Description**: Create unit tests for pager functionality.

**Implementation Details**:
- Create `tests/test_pager.c`
- Test page allocation/deallocation
- Test page read/write
- Test file creation and opening
- Test metadata page initialization
- Use simple test framework or asserts

**Files to Create**:
- `tests/test_pager.c`

**Dependencies**: P1.9

**Acceptance Criteria**:
- [ ] All pager functions have tests
- [ ] Tests cover edge cases (empty file, full cache, etc.)
- [ ] All tests pass
- [ ] No memory leaks in tests (valgrind clean)

**Complexity**: Medium

---

### Task P1.18: Buffer Pool Unit Tests
**Description**: Create unit tests for buffer pool.

**Implementation Details**:
- Create `tests/test_buffer_pool.c`
- Test cache hits and misses
- Test LRU eviction
- Test dirty page flushing
- Test cache at capacity

**Files to Create**:
- `tests/test_buffer_pool.c`

**Dependencies**: P1.8

**Acceptance Criteria**:
- [ ] LRU eviction verified
- [ ] Dirty page handling tested
- [ ] All tests pass
- [ ] No memory leaks

**Complexity**: Medium

---

### Task P1.19: B-tree Unit Tests
**Description**: Create comprehensive B-tree tests.

**Implementation Details**:
- Create `tests/test_btree.c`
- Test insertion of sequential keys
- Test insertion of random keys
- Test search for existing/non-existing keys
- Test node splitting
- Test tree structure validation
- Test cursor traversal

**Files to Create**:
- `tests/test_btree.c`

**Dependencies**: P1.16

**Acceptance Criteria**:
- [ ] Can insert 1000+ keys successfully
- [ ] Search finds all inserted keys
- [ ] Tree structure remains valid (B-tree properties)
- [ ] Cursor returns keys in sorted order
- [ ] All tests pass
- [ ] No memory leaks

**Complexity**: Complex

---

### Task P1.20: Integration Test - Persistence
**Description**: Test that data persists across program restarts.

**Implementation Details**:
- Create `tests/test_persistence.c`
- Insert data and close database
- Reopen database
- Verify all data is still present
- Test with various data sizes

**Files to Create**:
- `tests/test_persistence.c`

**Dependencies**: P1.19

**Acceptance Criteria**:
- [ ] Data survives database close/reopen
- [ ] No data corruption
- [ ] File format is stable
- [ ] Test passes consistently

**Complexity**: Medium

---

### Task P1.21: Memory Leak Testing
**Description**: Verify no memory leaks using valgrind.

**Implementation Details**:
- Run all tests under valgrind
- Fix any reported leaks
- Add valgrind target to Makefile
- Document memory management patterns

**Files to Create**:
- Update `Makefile`
- Create `docs/memory_management.md` (optional)

**Dependencies**: P1.17, P1.18, P1.19, P1.20

**Acceptance Criteria**:
- [ ] `make valgrind` runs all tests with valgrind
- [ ] Zero memory leaks reported
- [ ] Zero invalid memory accesses
- [ ] All memory properly freed

**Complexity**: Medium

---

### Task P1.22: Simple Demo Program
**Description**: Create a simple demo that showcases Phase 1 functionality.

**Implementation Details**:
- Create `src/demo_phase1.c`
- Create database, insert sample data
- Perform searches
- Traverse with cursor
- Print results
- Demonstrate persistence

**Files to Create**:
- `src/demo_phase1.c`

**Dependencies**: P1.16, P1.21

**Acceptance Criteria**:
- [ ] Demo compiles and runs successfully
- [ ] Clearly shows B-tree operations
- [ ] Output is readable and informative
- [ ] Demonstrates all major Phase 1 features

**Complexity**: Simple

---

## Task Summary

### Total Tasks: 22

**By Complexity**:
- Simple: 5 tasks
- Medium: 12 tasks
- Complex: 5 tasks

**By Category**:
- Project Setup: 3 tasks (P1.1 - P1.3)
- Pager Layer: 6 tasks (P1.4 - P1.9)
- B-tree Engine: 7 tasks (P1.10 - P1.16)
- Testing & Integration: 6 tasks (P1.17 - P1.22)

---

## Recommended Implementation Order

1. **Foundation** (P1.1 → P1.3): Set up project structure
2. **Basic I/O** (P1.4 → P1.7): Get file I/O working
3. **Caching** (P1.8 → P1.9): Add buffer pool
4. **B-tree Basics** (P1.10 → P1.13): Simple insertion and search
5. **B-tree Advanced** (P1.14 → P1.16): Splitting and cursors
6. **Validation** (P1.17 → P1.22): Comprehensive testing

---

## Phase 1 Completion Checklist

When all tasks are complete, verify:
- [ ] Can create new database file
- [ ] Can store INTEGER key-value pairs in B-tree
- [ ] Can retrieve stored values by key
- [ ] Can scan all values in sorted order using cursor
- [ ] Data persists across program restarts
- [ ] No memory leaks (valgrind clean)
- [ ] All unit tests pass
- [ ] Code compiles without warnings
- [ ] Basic documentation exists

**Phase 1 is complete when the above checklist is satisfied!**

---

## Next Steps After Phase 1

After completing Phase 1, you'll be ready for:
- **Phase 2**: SQL parser and basic CRUD operations
- Integration with actual SQL commands
- Table schema management
- Record serialization/deserialization

The storage engine built in Phase 1 will be the foundation for all subsequent phases!
