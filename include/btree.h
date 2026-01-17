#ifndef MOJODB_BTREE_H
#define MOJODB_BTREE_H

#include "common.h"
#include "pager.h"

/*
 * MojoDB B-tree Implementation
 *
 * A B-tree is a self-balancing tree data structure that maintains sorted data
 * and allows searches, sequential access, insertions, and deletions in
 * logarithmic time.
 *
 * Key characteristics:
 * - Keys stored in sorted order
 * - Internal nodes guide search, leaf nodes contain actual data
 * - All leaf nodes at same depth (balanced)
 * - Each node contains multiple keys (high fanout = fewer disk I/O)
 */

/* ============================================================
 * B-tree Configuration
 * ============================================================ */

/*
 * B-tree order (minimum degree)
 * - Each internal node has at least BTREE_ORDER children (except root)
 * - Each internal node has at most 2*BTREE_ORDER children
 * - Each node has at least BTREE_ORDER-1 keys (except root)
 * - Each node has at most 2*BTREE_ORDER-1 keys
 *
 * In practice, we maximize keys per node based on page size (4KB).
 */
#define BTREE_ORDER 4

/* ============================================================
 * Key and Value Types
 * ============================================================ */

typedef i64 BTreeKey;        /* 8-byte signed integer key (PRIMARY KEY) */

/* BTreeValue is now variable-length payload (serialized row data)
 * The value is stored inline in the cell, not as a separate allocation.
 * When retrieving a value, the caller receives:
 *   - Pointer to payload data (must be freed by caller)
 *   - Size of payload in bytes
 */

#define BTREE_KEY_SIZE sizeof(BTreeKey)  /* 8 bytes */

/* ============================================================
 * Cell Structures
 * ============================================================ */

/*
 * Leaf Cell (variable-length)
 * Stores a key and variable-length payload (serialized row data)
 *
 * Layout:
 * [key: 8 bytes][payload_size: 4 bytes][payload: variable bytes]
 *
 * NOTE: This is a flexible array member struct. The actual size depends
 * on payload_size. When allocating, use:
 *   size_t cell_size = LEAF_CELL_HEADER_SIZE + payload_size;
 */
typedef struct __attribute__((packed)) {
    BTreeKey key;           /* 8 bytes - PRIMARY KEY */
    u32 payload_size;       /* 4 bytes - size of payload in bytes */
    u8 payload[];           /* variable - serialized row data */
} LeafCell;

/* Cell header size (without payload) */
#define LEAF_CELL_HEADER_SIZE (sizeof(BTreeKey) + sizeof(u32))  /* 12 bytes */

/* Calculate total cell size given payload size */
#define LEAF_CELL_SIZE(payload_size) (LEAF_CELL_HEADER_SIZE + (payload_size))

/*
 * Internal Cell (12 bytes)
 * Stores a key and left child pointer
 *
 * Layout:
 * [key: 8 bytes][left_child: 4 bytes]
 *
 * Note: The rightmost child pointer is stored in InternalNodeHeader.right_child
 * This is a common B-tree optimization to save space.
 */
typedef struct __attribute__((packed)) {
    BTreeKey   key;         /* 8 bytes */
    page_num_t left_child;  /* 4 bytes */
} InternalCell;

#define INTERNAL_CELL_SIZE sizeof(InternalCell)  /* 12 bytes */

/* ============================================================
 * Maximum Keys per Node
 * ============================================================ */

/*
 * Leaf Node Capacity (variable-length cells)
 *
 * Available space: LEAF_NODE_USABLE_SIZE = 4078 bytes (P1.16: -4 for next_leaf)
 * Cell size: LEAF_CELL_HEADER_SIZE (12 bytes) + payload_size (variable)
 * Cell pointer: CELL_POINTER_SIZE = 2 bytes
 *
 * Max cells calculation (worst case - minimum payload):
 * - Minimum payload: 1 INTEGER column = 8 bytes
 * - Minimum cell: 12 + 8 = 20 bytes
 * - Max cells: 4078 / (20 + 2) = 185 cells
 *
 * NOTE: Actual max cells per page varies based on row sizes.
 * This constant represents the worst-case maximum when all rows
 * are at their smallest size.
 *
 * Constraint: A single cell + pointer must fit in one page:
 * - LEAF_CELL_HEADER_SIZE + payload_size + CELL_POINTER_SIZE <= LEAF_NODE_USABLE_SIZE
 * - payload_size <= 4078 - 12 - 2 = 4064 bytes
 */
#define LEAF_NODE_MAX_CELLS   185  /* Worst case: minimum payload size */

/*
 * Internal Node Capacity
 *
 * Available space: INTERNAL_NODE_USABLE_SIZE = 4078 bytes
 * Each cell: INTERNAL_CELL_SIZE = 12 bytes
 * Each cell pointer: CELL_POINTER_SIZE = 2 bytes
 * Max cells: 4078 / (12 + 2) = 291 cells
 *
 * Note: Internal nodes have N keys and N+1 children.
 * The rightmost child is stored in the header, so we have:
 * - N keys stored in cells
 * - N left children in cells
 * - 1 right child in header
 * Total: N+1 children
 *
 * Formula: N cells need N*12 bytes (data) + N*2 bytes (pointers) = N*14 bytes
 */
#define INTERNAL_NODE_MAX_CELLS  (INTERNAL_NODE_USABLE_SIZE / (INTERNAL_CELL_SIZE + CELL_POINTER_SIZE))  /* 291 */

/* Internal node has INTERNAL_NODE_MAX_CELLS keys and INTERNAL_NODE_MAX_CELLS+1 children */
#define INTERNAL_NODE_MAX_KEYS     INTERNAL_NODE_MAX_CELLS                          /* 291 */
#define INTERNAL_NODE_MAX_CHILDREN (INTERNAL_NODE_MAX_CELLS + 1)                    /* 292 */

/* Leaf node stores data, so max keys = max cells */
#define LEAF_NODE_MAX_KEYS         LEAF_NODE_MAX_CELLS                              /* 226 */

/* ============================================================
 * Minimum Keys (for B-tree invariant)
 * ============================================================ */

/*
 * B-tree invariant: Each node (except root) must be at least half full
 * - Leaf nodes: at least ⌊LEAF_NODE_MAX_KEYS/2⌋ keys
 * - Internal nodes: at least ⌊INTERNAL_NODE_MAX_KEYS/2⌋ keys
 *
 * Root node is exempt from this requirement and can have as few as 1 key.
 */
#define LEAF_NODE_MIN_KEYS      (LEAF_NODE_MAX_KEYS / 2)       /* 113 */
#define INTERNAL_NODE_MIN_KEYS  (INTERNAL_NODE_MAX_KEYS / 2)   /* 145 */

/* ============================================================
 * Split Thresholds
 * ============================================================ */

/*
 * When to split a node during insertion:
 * - Split when node is full (has MAX_KEYS)
 * - After split, both nodes should be at least half full
 */
#define LEAF_NODE_SPLIT_THRESHOLD     LEAF_NODE_MAX_KEYS       /* 226 */
#define INTERNAL_NODE_SPLIT_THRESHOLD INTERNAL_NODE_MAX_KEYS   /* 291 */

/* ============================================================
 * B-tree Structure
 * ============================================================ */

/*
 * B-tree handle
 *
 * Represents an entire B-tree stored in a pager.
 * Tracks the root page and provides access to the tree.
 */
typedef struct {
    Pager* pager;                /* Pager for disk I/O and buffering */
    page_num_t root_page_num;    /* Page number of root node */
} BTree;

/* ============================================================
 * Cursor Structure (P1.16)
 * ============================================================ */

/*
 * B-tree Cursor
 *
 * Provides sequential access to B-tree keys in sorted order.
 * Maintains current position in the tree for iteration.
 */
typedef struct {
    BTree* btree;              /* Associated B-tree */
    page_num_t current_page;   /* Current leaf page number */
    u16 cell_index;            /* Index of current cell in page */
    bool at_end;               /* True if cursor is past last key */
} Cursor;

/* ============================================================
 * B-tree Operations (to be implemented in P1.11+)
 * ============================================================ */

/*
 * Initialize a new B-tree
 *
 * Creates a new empty B-tree with a root leaf node.
 *
 * @param pager      Pager instance for storage
 * @param btree_out  Output pointer for created B-tree
 * @return           STATUS_SUCCESS or error code
 */
Status btree_init(Pager* pager, BTree** btree_out);

/*
 * Open an existing B-tree
 *
 * Opens a B-tree from an existing root page.
 *
 * @param pager          Pager instance
 * @param root_page_num  Root page number
 * @param btree_out      Output pointer for opened B-tree
 * @return               STATUS_SUCCESS or error code
 */
Status btree_open(Pager* pager, page_num_t root_page_num, BTree** btree_out);

/*
 * Close a B-tree
 *
 * Flushes any pending changes and releases resources.
 *
 * @param btree  B-tree to close
 * @return       STATUS_SUCCESS or error code
 */
Status btree_close(BTree* btree);

/*
 * Search for a key in the B-tree
 *
 * Traverses the tree to find a key and returns its payload (serialized row data).
 * The payload is allocated and must be freed by the caller.
 *
 * @param btree        B-tree instance
 * @param key          Key to search for
 * @param payload_out  Output pointer for payload data (caller must free)
 * @param size_out     Output pointer for payload size in bytes
 * @return             STATUS_SUCCESS if found, STATUS_NOT_FOUND if not found
 */
Status btree_search(BTree* btree, BTreeKey key, u8** payload_out, u32* size_out);

/*
 * Insert a key-payload pair into the B-tree
 *
 * Inserts a new key with serialized row data. If the key already exists,
 * updates the payload. Handles node splits as necessary to maintain B-tree properties.
 *
 * @param btree         B-tree instance
 * @param key           Key to insert (PRIMARY KEY)
 * @param payload       Serialized row data to store (copied into cell)
 * @param payload_size  Size of payload in bytes
 * @return              STATUS_SUCCESS or error code
 */
Status btree_insert(BTree* btree, BTreeKey key, const u8* payload, u32 payload_size);

/*
 * Delete a key from the B-tree
 *
 * Removes a key-value pair from the tree. Handles merging and rebalancing
 * as necessary to maintain B-tree properties.
 *
 * @param btree  B-tree instance
 * @param key    Key to delete
 * @return       STATUS_SUCCESS or STATUS_NOT_FOUND
 */
Status btree_delete(BTree* btree, BTreeKey key);

/* ============================================================
 * Cursor Operations (P1.16)
 * ============================================================ */

/*
 * Create a cursor pointing to the start of the B-tree
 *
 * Initializes a cursor positioned at the first (leftmost) key.
 * If the tree is empty, the cursor is positioned at end.
 *
 * @param btree       B-tree instance
 * @param cursor_out  Output pointer for created cursor
 * @return            STATUS_SUCCESS or error code
 */
Status cursor_create(BTree* btree, Cursor** cursor_out);

/*
 * Advance cursor to the next key
 *
 * Moves the cursor to the next key in sorted order.
 * If already at the last key, sets cursor to end.
 *
 * @param cursor  Cursor to advance
 * @return        STATUS_SUCCESS or STATUS_NOT_FOUND if at end
 */
Status cursor_advance(Cursor* cursor);

/*
 * Get the key at the current cursor position
 *
 * Returns the key the cursor is currently pointing to.
 *
 * @param cursor   Cursor instance
 * @param key_out  Output pointer for key
 * @return         STATUS_SUCCESS or STATUS_NOT_FOUND if at end
 */
Status cursor_get_key(Cursor* cursor, BTreeKey* key_out);

/*
 * Get the payload at the current cursor position
 *
 * Returns the serialized row data the cursor is currently pointing to.
 * The payload is allocated and must be freed by the caller.
 *
 * @param cursor       Cursor instance
 * @param payload_out  Output pointer for payload data (caller must free)
 * @param size_out     Output pointer for payload size in bytes
 * @return             STATUS_SUCCESS or STATUS_NOT_FOUND if at end
 */
Status cursor_get_value(Cursor* cursor, u8** payload_out, u32* size_out);

/*
 * Check if cursor is at end
 *
 * Returns true if the cursor is past the last key.
 *
 * @param cursor  Cursor instance
 * @return        true if at end, false otherwise
 */
bool cursor_at_end(Cursor* cursor);

/*
 * Close a cursor and free resources
 *
 * Releases memory associated with the cursor.
 *
 * @param cursor  Cursor to close
 * @return        STATUS_SUCCESS or error code
 */
Status cursor_close(Cursor* cursor);

/* ============================================================
 * Compile-time Validation
 * ============================================================ */

/*
 * Ensure cell structures fit within page boundaries
 * NOTE: LeafCell is now variable-length, so we validate the header size only
 */
_Static_assert(LEAF_CELL_HEADER_SIZE == 12,
    "LeafCell header must be 12 bytes (8-byte key + 4-byte size)");

_Static_assert(INTERNAL_CELL_SIZE == 12,
    "InternalCell must be 12 bytes");

/*
 * Ensure at least one cell fits per node
 */
_Static_assert(LEAF_NODE_MAX_CELLS >= 1,
    "Leaf node must hold at least 1 cell");

_Static_assert(INTERNAL_NODE_MAX_CELLS >= 1,
    "Internal node must hold at least 1 cell");

/*
 * Ensure reasonable capacity
 * (With 4KB pages, we should be able to store many cells)
 * NOTE: With variable-length cells, LEAF_NODE_MAX_CELLS is now 185 (worst case)
 */
_Static_assert(LEAF_NODE_MAX_CELLS >= 100,
    "Leaf node should hold at least 100 cells for efficiency");

_Static_assert(INTERNAL_NODE_MAX_CELLS >= 200,
    "Internal node should hold at least 200 cells for efficiency");

/*
 * Ensure minimum keys requirement is sensible
 */
_Static_assert(LEAF_NODE_MIN_KEYS >= 1,
    "Leaf node minimum must be at least 1 key");

_Static_assert(INTERNAL_NODE_MIN_KEYS >= 1,
    "Internal node minimum must be at least 1 key");

/*
 * Ensure splitting is possible
 * After split, both nodes should have at least MIN_KEYS
 */
_Static_assert(LEAF_NODE_MAX_KEYS >= 2 * LEAF_NODE_MIN_KEYS,
    "Leaf node split must create two valid nodes");

_Static_assert(INTERNAL_NODE_MAX_KEYS >= 2 * INTERNAL_NODE_MIN_KEYS,
    "Internal node split must create two valid nodes");

#endif /* MOJODB_BTREE_H */
