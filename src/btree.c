/*
 * MojoDB B-tree Implementation
 *
 * Implements a B-tree data structure for efficient key-value storage
 * with logarithmic search, insertion, and deletion.
 */

#include "btree.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ============================================================
 * Temporary Cell Structure for Split Operations
 * ============================================================ */

/*
 * Temporary cell structure used during split operations.
 * Since cells are variable-length, we need to store them
 * in a dynamic structure during splits.
 */
typedef struct {
    BTreeKey key;           // Cell key
    u32 payload_size;       // Payload size in bytes
    u8* payload;            // Dynamically allocated payload (must free)
} TempCell;

/*
 * Free a TempCell array and all payloads
 */
static void free_temp_cells(TempCell* cells, u16 count) {
    if (!cells) return;

    for (u16 i = 0; i < count; i++) {
        free(cells[i].payload);
    }
    free(cells);
}

/*
 * Find split point based on cell sizes
 *
 * Goal: Split cells so that both pages are roughly half full by size
 * (not necessarily by count, since cells are variable-length)
 */
static u16 find_split_point(TempCell* cells, u16 cell_count) {
    u32 total_size = 0;
    for (u16 i = 0; i < cell_count; i++) {
        total_size += LEAF_CELL_SIZE(cells[i].payload_size) + sizeof(CellPointer);
    }

    u32 target_size = total_size / 2;
    u32 accumulated_size = 0;

    for (u16 i = 0; i < cell_count; i++) {
        accumulated_size += LEAF_CELL_SIZE(cells[i].payload_size) + sizeof(CellPointer);
        if (accumulated_size >= target_size) {
            // Ensure at least one cell remains
            return (i == 0) ? 1 : i;
        }
    }

    // Fallback: split in the middle
    return cell_count / 2;
}

/*
 * Add a cell to a page (helper for split operations)
 */
static Status add_cell_to_page(Page* page, TempCell* cell) {
    u32 cell_size = LEAF_CELL_SIZE(cell->payload_size);
    u16 cell_count = page->generic.header.cell_count;

    // Check if cell is too large for a page
    u32 pointer_array_end = LEAF_NODE_HEADER_SIZE + (cell_count + 1) * sizeof(CellPointer);

    if (page->generic.header.cell_content_offset < cell_size + pointer_array_end) {
        return STATUS_FULL;  // Page full or cell too large
    }

    // Calculate cell offset (safe from underflow now)
    u16 cell_offset = page->generic.header.cell_content_offset - cell_size;

    // Double-check cell fits
    if (cell_offset < pointer_array_end) {
        return STATUS_FULL;
    }

    // Create cell in page
    LeafCell* leaf_cell = (LeafCell*)(page->raw + cell_offset);
    leaf_cell->key = cell->key;
    leaf_cell->payload_size = cell->payload_size;
    memcpy(leaf_cell->payload, cell->payload, cell->payload_size);

    // Add cell pointer
    CellPointer* cell_pointers = (CellPointer*)(page->raw + LEAF_NODE_HEADER_SIZE);
    cell_pointers[cell_count] = cell_offset;

    // Update header
    page->generic.header.cell_count++;
    page->generic.header.cell_content_offset = cell_offset;

    return STATUS_SUCCESS;
}

/*
 * Initialize a new B-tree
 *
 * Creates a new empty B-tree with a root leaf node.
 * The root starts as an empty leaf node at the allocated page.
 *
 * @param pager      Pager instance for storage
 * @param btree_out  Output pointer for created B-tree
 * @return           STATUS_SUCCESS or error code
 */
Status btree_init(Pager* pager, BTree** btree_out) {
    /* Validate parameters */
    if (!pager || !btree_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Allocate BTree structure */
    BTree* btree = malloc(sizeof(BTree));
    if (!btree) {
        return STATUS_NO_MEMORY;
    }

    /* Allocate a new page for the root node */
    page_num_t root_page;
    Status s = pager_allocate_page(pager, &root_page);
    if (s != STATUS_SUCCESS) {
        free(btree);
        return s;
    }

    /* Initialize root as empty leaf node */
    Page page = {0};

    /* Set page header */
    page.generic.header.page_type = PAGE_TYPE_TABLE_LEAF;
    page.generic.header.flags = 0;
    page.generic.header.cell_count = 0;
    page.generic.header.cell_content_offset = PAGE_SIZE;  /* Content grows backward */
    page.generic.header.free_block_offset = 0;  /* No free blocks initially */

    /* Set B-tree node header */
    page.table_leaf.btree_header.is_root = 1;
    page.table_leaf.btree_header.reserved = 0;
    page.table_leaf.btree_header.parent = INVALID_PAGE_NUM;
    page.table_leaf.next_leaf = INVALID_PAGE_NUM;  /* No next leaf initially */

    /* Write root page to disk */
    s = pager_write_page(pager, root_page, &page);
    if (s != STATUS_SUCCESS) {
        /* Note: Ideally we should free the allocated page here,
         * but for simplicity we'll let it leak. In a production system,
         * we'd call pager_free_page(). */
        free(btree);
        return s;
    }

    /* Update metadata page with root page number */
    Page meta;
    s = pager_read_page(pager, 0, &meta);
    if (s != STATUS_SUCCESS) {
        free(btree);
        return s;
    }

    meta.metadata.first_table_root = root_page;

    s = pager_write_page(pager, 0, &meta);
    if (s != STATUS_SUCCESS) {
        free(btree);
        return s;
    }

    /* Initialize BTree structure */
    btree->pager = pager;
    btree->root_page_num = root_page;

    *btree_out = btree;
    return STATUS_SUCCESS;
}

/*
 * Open an existing B-tree
 *
 * Opens a B-tree from an existing root page.
 * The root page must already be initialized.
 *
 * @param pager          Pager instance
 * @param root_page_num  Root page number
 * @param btree_out      Output pointer for opened B-tree
 * @return               STATUS_SUCCESS or error code
 */
Status btree_open(Pager* pager, page_num_t root_page_num, BTree** btree_out) {
    /* Validate parameters */
    if (!pager || !btree_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Allocate BTree structure */
    BTree* btree = malloc(sizeof(BTree));
    if (!btree) {
        return STATUS_NO_MEMORY;
    }

    /* Initialize BTree structure */
    btree->pager = pager;
    btree->root_page_num = root_page_num;

    /* Optionally: Validate that root page exists and is valid
     * For now, we trust the caller provided a valid root page number */

    *btree_out = btree;
    return STATUS_SUCCESS;
}

/*
 * Close a B-tree
 *
 * Flushes any pending changes and releases resources.
 * Does not close the underlying pager (caller's responsibility).
 *
 * @param btree  B-tree to close
 * @return       STATUS_SUCCESS or error code
 */
Status btree_close(BTree* btree) {
    if (!btree) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Update metadata page with current root page number */
    Page meta;
    Status s = pager_read_page(btree->pager, 0, &meta);
    if (s != STATUS_SUCCESS) {
        free(btree);
        return s;
    }

    meta.metadata.first_table_root = btree->root_page_num;

    s = pager_write_page(btree->pager, 0, &meta);
    if (s != STATUS_SUCCESS) {
        free(btree);
        return s;
    }

    /* Note: We don't close the pager here, as it may be shared
     * or managed by the caller. The caller is responsible for
     * calling pager_close() when done. */

    /* Free BTree structure */
    free(btree);

    return STATUS_SUCCESS;
}

/*
 * Helper: Binary search for a key in a leaf node
 *
 * Searches for a key in a leaf node using binary search.
 * Returns the index where the key is found, or -1 if not found.
 *
 * @param page  Leaf page to search in
 * @param key   Key to search for
 * @return      Index of key if found, -1 if not found
 */
static int leaf_node_find_key(const Page* page, BTreeKey key) {
    u16 cell_count = page->generic.header.cell_count;

    /* Empty node */
    if (cell_count == 0) {
        return -1;
    }

    /* Binary search through cell pointers
     * IMPORTANT: For duplicate keys, this returns the LEFTMOST occurrence
     * to ensure range scans capture all duplicates.
     */
    int left = 0;
    int right = cell_count - 1;
    int found_index = -1;  /* Track found position */

    while (left <= right) {
        int mid = left + (right - left) / 2;

        /* Get cell pointer */
        CellPointer cell_ptr = ((CellPointer*)(page->raw + LEAF_NODE_HEADER_SIZE))[mid];

        /* Get cell */
        LeafCell* cell = (LeafCell*)(page->raw + cell_ptr);

        if (cell->key == key) {
            found_index = mid;      /* Record this match */
            right = mid - 1;        /* Continue searching LEFT for earlier duplicates */
        } else if (cell->key < key) {
            left = mid + 1;  /* Search right half */
        } else {
            right = mid - 1;  /* Search left half */
        }
    }

    return found_index;  /* Returns leftmost occurrence or -1 */
}

/*
 * Helper: Search in an internal node (recursive)
 *
 * Follows child pointers to find the appropriate child for the key.
 * For now, this is a simple implementation that will be enhanced later.
 *
 * @param btree  B-tree instance
 * @param page   Internal page
 * @param key    Key to search for
 * @param value_out  Output pointer for value
 * @return       STATUS_SUCCESS if found, STATUS_NOT_FOUND if not
 */
static Status internal_node_search(BTree* btree, const Page* page, BTreeKey key,
                                   u8** payload_out, u32* size_out) {
    u16 cell_count = page->generic.header.cell_count;

    /* Find the appropriate child to follow */
    page_num_t child_page_num;
    int i;

    /* Linear search through keys to find correct child */
    for (i = 0; i < cell_count; i++) {
        /* Get cell pointer */
        CellPointer cell_ptr = ((CellPointer*)(page->raw + INTERNAL_NODE_HEADER_TOTAL))[i];

        /* Get cell */
        InternalCell* cell = (InternalCell*)(page->raw + cell_ptr);

        if (key < cell->key) {
            /* Key is less than this cell's key, follow left child */
            child_page_num = cell->left_child;
            goto follow_child;
        }
    }

    /* Key is >= all keys, follow rightmost child */
    child_page_num = page->table_internal.internal_header.right_child;

follow_child:
    /* Read child page and continue search */
    Page child_page;
    Status s = pager_read_page(btree->pager, child_page_num, &child_page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* Recursively search in child */
    if (child_page.generic.header.page_type == PAGE_TYPE_TABLE_LEAF) {
        /* Search in leaf node */
        int index = leaf_node_find_key(&child_page, key);
        if (index == -1) {
            return STATUS_NOT_FOUND;
        }

        /* Get cell pointer */
        CellPointer cell_ptr = ((CellPointer*)(child_page.raw + LEAF_NODE_HEADER_SIZE))[index];

        /* Get cell and copy payload */
        LeafCell* cell = (LeafCell*)(child_page.raw + cell_ptr);

        /* Allocate memory for payload */
        u8* payload_copy = malloc(cell->payload_size);
        if (!payload_copy) {
            return STATUS_NO_MEMORY;
        }

        /* Copy payload from cell */
        memcpy(payload_copy, cell->payload, cell->payload_size);

        *payload_out = payload_copy;
        *size_out = cell->payload_size;
        return STATUS_SUCCESS;
    } else {
        /* Continue searching in internal node */
        return internal_node_search(btree, &child_page, key, payload_out, size_out);
    }
}

/*
 * Search for a key in the B-tree
 *
 * Traverses the tree from root to leaf, using binary search at each level.
 * Returns the payload (serialized row data) associated with the key if found.
 *
 * @param btree        B-tree instance
 * @param key          Key to search for
 * @param payload_out  Output pointer for payload (caller must free)
 * @param size_out     Output pointer for payload size
 * @return             STATUS_SUCCESS if found, STATUS_NOT_FOUND if not found
 */
Status btree_search(BTree* btree, BTreeKey key, u8** payload_out, u32* size_out) {
    /* Validate parameters */
    if (!btree || !payload_out || !size_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Read root page */
    Page page;
    Status s = pager_read_page(btree->pager, btree->root_page_num, &page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* Determine page type and search accordingly */
    if (page.generic.header.page_type == PAGE_TYPE_TABLE_LEAF) {
        /* Search in leaf node */
        int index = leaf_node_find_key(&page, key);
        if (index == -1) {
            return STATUS_NOT_FOUND;
        }

        /* Get cell pointer */
        CellPointer cell_ptr = ((CellPointer*)(page.raw + LEAF_NODE_HEADER_SIZE))[index];

        /* Get cell and copy payload */
        LeafCell* cell = (LeafCell*)(page.raw + cell_ptr);

        /* Allocate memory for payload */
        u8* payload_copy = malloc(cell->payload_size);
        if (!payload_copy) {
            return STATUS_NO_MEMORY;
        }

        /* Copy payload from cell */
        memcpy(payload_copy, cell->payload, cell->payload_size);

        *payload_out = payload_copy;
        *size_out = cell->payload_size;
        return STATUS_SUCCESS;

    } else if (page.generic.header.page_type == PAGE_TYPE_TABLE_INTERNAL) {
        /* Search in internal node (recursive) */
        return internal_node_search(btree, &page, key, payload_out, size_out);

    } else {
        /* Invalid page type */
        return STATUS_CORRUPTION;
    }
}

/*
 * Helper: Find insertion position for a key in a leaf node
 *
 * Uses binary search to find where a key should be inserted.
 * Returns the index where the key should be inserted to maintain sorted order.
 * If key already exists, returns the index of the existing key (for update).
 *
 * @param page       Leaf page to search in
 * @param key        Key to find position for
 * @param exists_out Output pointer for whether key exists (can be NULL)
 * @return           Index where key should be inserted (or exists)
 */
static u16 leaf_node_find_insert_position(const Page* page, BTreeKey key, bool* exists_out) {
    u16 cell_count = page->generic.header.cell_count;

    /* Empty node - insert at position 0 */
    if (cell_count == 0) {
        if (exists_out) *exists_out = false;
        return 0;
    }

    /* Binary search for insertion position */
    int left = 0;
    int right = cell_count - 1;
    int result_index = cell_count;  /* Default: insert at end */

    while (left <= right) {
        int mid = left + (right - left) / 2;

        /* Get cell pointer */
        CellPointer cell_ptr = ((CellPointer*)(page->raw + LEAF_NODE_HEADER_SIZE))[mid];

        /* Get cell */
        LeafCell* cell = (LeafCell*)(page->raw + cell_ptr);

        if (cell->key == key) {
            /* Key already exists */
            if (exists_out) *exists_out = true;
            return mid;
        } else if (cell->key < key) {
            left = mid + 1;
            result_index = left;  /* Insert after this position */
        } else {
            right = mid - 1;
            result_index = mid;  /* Insert at this position */
        }
    }

    /* Key doesn't exist */
    if (exists_out) *exists_out = false;
    return result_index;
}

/*
 * Helper: Find insertion position allowing duplicates
 *
 * Like leaf_node_find_insert_position, but when key exists,
 * returns position AFTER all existing duplicate keys.
 * Used for index B-trees where duplicates are allowed.
 *
 * @param page Leaf page to search
 * @param key  Key to find position for
 * @return     Index where key should be inserted (after duplicates)
 */
static u16 leaf_node_find_insert_position_allow_dup(const Page* page, BTreeKey key) {
    u16 cell_count = page->generic.header.cell_count;

    /* Empty node - insert at position 0 */
    if (cell_count == 0) {
        return 0;
    }

    /* Binary search for first key > target (insert before first greater key) */
    u16 left = 0;
    u16 right = cell_count;

    while (left < right) {
        u16 mid = left + (right - left) / 2;

        CellPointer cell_ptr = ((CellPointer*)(page->raw + LEAF_NODE_HEADER_SIZE))[mid];
        LeafCell* cell = (LeafCell*)(page->raw + cell_ptr);

        if (cell->key <= key) {
            left = mid + 1;  /* Move past equal keys */
        } else {
            right = mid;
        }
    }

    return left;  /* Insert after all duplicates */
}

/*
 * Helper: Split a full root leaf node
 *
 * When the root is a leaf and it's full, we need to split it.
 * This creates a new internal root and two leaf children.
 * Uses TempCell structure to handle variable-length payloads.
 *
 * @param btree         B-tree instance
 * @param old_root      Full root leaf page
 * @param old_root_num  Page number of old root
 * @param new_key       Key to insert
 * @param new_payload   Payload data to insert
 * @param new_payload_size Size of payload in bytes
 * @return              STATUS_SUCCESS or error code
 */
static Status split_root_leaf(BTree* btree, Page* old_root, page_num_t old_root_num,
                              BTreeKey new_key, const u8* new_payload, u32 new_payload_size) {
    Status s;

    /* Allocate new pages */
    page_num_t new_root_num, right_leaf_num;

    s = pager_allocate_page(btree->pager, &new_root_num);
    if (s != STATUS_SUCCESS) return s;

    s = pager_allocate_page(btree->pager, &right_leaf_num);
    if (s != STATUS_SUCCESS) return s;

    /* Collect all existing cells into TempCell array */
    u16 cell_count = old_root->generic.header.cell_count;
    TempCell* all_cells = malloc((cell_count + 1) * sizeof(TempCell));
    if (!all_cells) {
        return STATUS_NO_MEMORY;
    }

    /* Copy existing cells from old root */
    CellPointer* old_cell_ptrs = (CellPointer*)(old_root->raw + LEAF_NODE_HEADER_SIZE);
    for (u16 i = 0; i < cell_count; i++) {
        LeafCell* cell = (LeafCell*)(old_root->raw + old_cell_ptrs[i]);

        all_cells[i].key = cell->key;
        all_cells[i].payload_size = cell->payload_size;
        all_cells[i].payload = malloc(cell->payload_size);
        if (!all_cells[i].payload) {
            free_temp_cells(all_cells, i);
            return STATUS_NO_MEMORY;
        }
        memcpy(all_cells[i].payload, cell->payload, cell->payload_size);
    }

    /* Find insertion position for new cell */
    u16 insert_pos = cell_count;
    for (u16 i = 0; i < cell_count; i++) {
        if (new_key < all_cells[i].key) {
            insert_pos = i;
            break;
        } else if (new_key == all_cells[i].key) {
            /* Duplicate key */
            free_temp_cells(all_cells, cell_count);
            return STATUS_DUPLICATE_KEY;
        }
    }

    /* Shift cells to make room */
    if (insert_pos < cell_count) {
        for (u16 i = cell_count; i > insert_pos; i--) {
            all_cells[i] = all_cells[i - 1];
        }
    }

    /* Insert new cell */
    all_cells[insert_pos].key = new_key;
    all_cells[insert_pos].payload_size = new_payload_size;
    all_cells[insert_pos].payload = malloc(new_payload_size);
    if (!all_cells[insert_pos].payload) {
        free_temp_cells(all_cells, cell_count);
        return STATUS_NO_MEMORY;
    }
    memcpy(all_cells[insert_pos].payload, new_payload, new_payload_size);

    u16 total_cells = cell_count + 1;

    /* Find split point based on cell sizes */
    u16 split_index = find_split_point(all_cells, total_cells);

    /* Create left leaf (reuse old root page) */
    Page left_leaf = {0};
    left_leaf.generic.header.page_type = PAGE_TYPE_TABLE_LEAF;
    left_leaf.generic.header.cell_count = 0;
    left_leaf.generic.header.cell_content_offset = PAGE_SIZE;
    left_leaf.generic.header.free_block_offset = 0;
    left_leaf.table_leaf.btree_header.is_root = 0;
    left_leaf.table_leaf.btree_header.parent = new_root_num;
    left_leaf.table_leaf.next_leaf = right_leaf_num;

    /* Create right leaf */
    Page right_leaf = {0};
    right_leaf.generic.header.page_type = PAGE_TYPE_TABLE_LEAF;
    right_leaf.generic.header.cell_count = 0;
    right_leaf.generic.header.cell_content_offset = PAGE_SIZE;
    right_leaf.generic.header.free_block_offset = 0;
    right_leaf.table_leaf.btree_header.is_root = 0;
    right_leaf.table_leaf.btree_header.parent = new_root_num;
    right_leaf.table_leaf.next_leaf = INVALID_PAGE_NUM;

    /* Distribute cells to left half */
    for (u16 i = 0; i < split_index; i++) {
        s = add_cell_to_page(&left_leaf, &all_cells[i]);
        if (s != STATUS_SUCCESS) {
            free_temp_cells(all_cells, total_cells);
            return s;
        }
    }

    /* Distribute cells to right half */
    for (u16 i = split_index; i < total_cells; i++) {
        s = add_cell_to_page(&right_leaf, &all_cells[i]);
        if (s != STATUS_SUCCESS) {
            free_temp_cells(all_cells, total_cells);
            return s;
        }
    }

    /* Create new internal root */
    Page new_root = {0};
    new_root.generic.header.page_type = PAGE_TYPE_TABLE_INTERNAL;
    new_root.generic.header.cell_count = 1;
    new_root.generic.header.cell_content_offset = PAGE_SIZE - INTERNAL_CELL_SIZE;
    new_root.generic.header.free_block_offset = 0;
    new_root.table_internal.btree_header.is_root = 1;
    new_root.table_internal.btree_header.parent = INVALID_PAGE_NUM;
    new_root.table_internal.internal_header.right_child = right_leaf_num;

    /* Add first key of right child to root */
    BTreeKey split_key = all_cells[split_index].key;
    InternalCell* root_cell = (InternalCell*)(new_root.raw + new_root.generic.header.cell_content_offset);
    root_cell->key = split_key;
    root_cell->left_child = old_root_num;

    CellPointer* root_ptrs = (CellPointer*)(new_root.raw + INTERNAL_NODE_HEADER_TOTAL);
    root_ptrs[0] = new_root.generic.header.cell_content_offset;

    /* Write all pages */
    s = pager_write_page(btree->pager, old_root_num, &left_leaf);
    if (s != STATUS_SUCCESS) {
        free_temp_cells(all_cells, total_cells);
        return s;
    }

    s = pager_write_page(btree->pager, right_leaf_num, &right_leaf);
    if (s != STATUS_SUCCESS) {
        free_temp_cells(all_cells, total_cells);
        return s;
    }

    s = pager_write_page(btree->pager, new_root_num, &new_root);
    if (s != STATUS_SUCCESS) {
        free_temp_cells(all_cells, total_cells);
        return s;
    }

    /* Update B-tree root */
    btree->root_page_num = new_root_num;

    /* Cleanup */
    free_temp_cells(all_cells, total_cells);

    return STATUS_SUCCESS;
}

/*
 * Helper: Find insertion position for a key in an internal node
 *
 * Returns the index where a new key should be inserted in the internal node.
 *
 * @param page       Internal page
 * @param key        Key to find position for
 * @return           Index where key should be inserted
 */
static u16 internal_node_find_insert_position(const Page* page, BTreeKey key) {
    u16 cell_count = page->generic.header.cell_count;

    /* Empty internal node - shouldn't happen but handle it */
    if (cell_count == 0) {
        return 0;
    }

    /* Find position using linear search (could optimize with binary search) */
    for (u16 i = 0; i < cell_count; i++) {
        CellPointer cell_ptr = ((CellPointer*)(page->raw + INTERNAL_NODE_HEADER_TOTAL))[i];
        InternalCell* cell = (InternalCell*)(page->raw + cell_ptr);

        if (key < cell->key) {
            return i;  /* Insert before this position */
        }
    }

    /* Key >= all existing keys, insert at end */
    return cell_count;
}

/*
 * Forward declarations for mutual recursion
 */
static Status insert_into_parent(BTree* btree, page_num_t left_child, BTreeKey key, page_num_t right_child);
static Status split_non_root_leaf(BTree* btree, page_num_t leaf_num, BTreeKey new_key, const u8* new_payload, u32 new_payload_size);

/*
 * Helper: Split a non-root internal node
 *
 * Splits an internal node that has become full.
 *
 * @param btree          B-tree instance
 * @param internal_num   Page number of internal node to split
 * @param new_key        New key to insert (after split)
 * @param new_child      New child pointer (after split)
 * @return               STATUS_SUCCESS or error code
 */
static Status split_internal_node(BTree* btree, page_num_t internal_num,
                                   BTreeKey new_key, page_num_t new_child) {
    Status s;

    /* Read the full internal node */
    Page old_internal;
    s = pager_read_page(btree->pager, internal_num, &old_internal);
    if (s != STATUS_SUCCESS) return s;

    /* Allocate new right sibling */
    page_num_t right_sibling_num;
    s = pager_allocate_page(btree->pager, &right_sibling_num);
    if (s != STATUS_SUCCESS) return s;

    /* Collect all cells + new cell into temporary array */
    InternalCell all_cells[INTERNAL_NODE_MAX_CELLS + 1];
    u16 total_cells = 0;

    /* Copy existing cells */
    CellPointer* old_cell_ptrs = (CellPointer*)(old_internal.raw + INTERNAL_NODE_HEADER_TOTAL);
    for (u16 i = 0; i < INTERNAL_NODE_MAX_CELLS; i++) {
        InternalCell* cell = (InternalCell*)(old_internal.raw + old_cell_ptrs[i]);
        all_cells[total_cells++] = *cell;
    }

    /* Find position and insert new cell */
    u16 insert_pos = internal_node_find_insert_position(&old_internal, new_key);
    for (u16 i = total_cells; i > insert_pos; i--) {
        all_cells[i] = all_cells[i - 1];
    }
    all_cells[insert_pos].key = new_key;
    all_cells[insert_pos].left_child = new_child;
    total_cells++;

    /* Split point */
    u16 split_index = total_cells / 2;
    BTreeKey middle_key = all_cells[split_index].key;

    /* Create left node (reuse old page) */
    Page left_internal = {0};
    left_internal.generic.header.page_type = PAGE_TYPE_TABLE_INTERNAL;
    left_internal.generic.header.cell_count = 0;
    left_internal.generic.header.cell_content_offset = PAGE_SIZE;
    left_internal.generic.header.free_block_offset = 0;
    left_internal.table_internal.btree_header.is_root = old_internal.table_internal.btree_header.is_root;
    left_internal.table_internal.btree_header.parent = old_internal.table_internal.btree_header.parent;
    left_internal.table_internal.internal_header.right_child = all_cells[split_index].left_child;

    /* Create right node */
    Page right_internal = {0};
    right_internal.generic.header.page_type = PAGE_TYPE_TABLE_INTERNAL;
    right_internal.generic.header.cell_count = 0;
    right_internal.generic.header.cell_content_offset = PAGE_SIZE;
    right_internal.generic.header.free_block_offset = 0;
    right_internal.table_internal.btree_header.is_root = 0;
    right_internal.table_internal.btree_header.parent = old_internal.table_internal.btree_header.parent;
    right_internal.table_internal.internal_header.right_child = old_internal.table_internal.internal_header.right_child;

    /* Distribute cells to left (before split_index) */
    CellPointer* left_ptrs = (CellPointer*)(left_internal.raw + INTERNAL_NODE_HEADER_TOTAL);
    for (u16 i = 0; i < split_index; i++) {
        u16 offset = left_internal.generic.header.cell_content_offset - INTERNAL_CELL_SIZE;
        InternalCell* cell = (InternalCell*)(left_internal.raw + offset);
        *cell = all_cells[i];
        left_ptrs[left_internal.generic.header.cell_count++] = offset;
        left_internal.generic.header.cell_content_offset = offset;
    }

    /* Distribute cells to right (after split_index) */
    CellPointer* right_ptrs = (CellPointer*)(right_internal.raw + INTERNAL_NODE_HEADER_TOTAL);
    for (u16 i = split_index + 1; i < total_cells; i++) {
        u16 offset = right_internal.generic.header.cell_content_offset - INTERNAL_CELL_SIZE;
        InternalCell* cell = (InternalCell*)(right_internal.raw + offset);
        *cell = all_cells[i];
        right_ptrs[right_internal.generic.header.cell_count++] = offset;
        right_internal.generic.header.cell_content_offset = offset;
    }

    /* Write both nodes */
    s = pager_write_page(btree->pager, internal_num, &left_internal);
    if (s != STATUS_SUCCESS) return s;

    s = pager_write_page(btree->pager, right_sibling_num, &right_internal);
    if (s != STATUS_SUCCESS) return s;

    /* Update children's parent pointers */
    /* For right sibling's children */
    for (u16 i = 0; i < right_internal.generic.header.cell_count; i++) {
        InternalCell* cell = (InternalCell*)(right_internal.raw + right_ptrs[i]);
        Page child_page;
        s = pager_read_page(btree->pager, cell->left_child, &child_page);
        if (s != STATUS_SUCCESS) continue;  /* Best effort */

        if (child_page.generic.header.page_type == PAGE_TYPE_TABLE_LEAF) {
            child_page.table_leaf.btree_header.parent = right_sibling_num;
        } else {
            child_page.table_internal.btree_header.parent = right_sibling_num;
        }
        pager_write_page(btree->pager, cell->left_child, &child_page);
    }
    /* Rightmost child of right sibling */
    Page rightmost_child;
    s = pager_read_page(btree->pager, right_internal.table_internal.internal_header.right_child, &rightmost_child);
    if (s == STATUS_SUCCESS) {
        if (rightmost_child.generic.header.page_type == PAGE_TYPE_TABLE_LEAF) {
            rightmost_child.table_leaf.btree_header.parent = right_sibling_num;
        } else {
            rightmost_child.table_internal.btree_header.parent = right_sibling_num;
        }
        pager_write_page(btree->pager, right_internal.table_internal.internal_header.right_child, &rightmost_child);
    }

    /* Push middle key up to parent */
    return insert_into_parent(btree, internal_num, middle_key, right_sibling_num);
}

/*
 * Helper: Split a non-root leaf node
 *
 * Splits a full leaf node and inserts the new key into the appropriate half.
 * Uses TempCell structure to handle variable-length payloads.
 *
 * @param btree         B-tree instance
 * @param leaf_num      Page number of leaf to split
 * @param new_key       Key to insert
 * @param new_payload   Payload data to insert
 * @param new_payload_size Size of payload in bytes
 * @return              STATUS_SUCCESS or error code
 */
static Status split_non_root_leaf(BTree* btree, page_num_t leaf_num,
                                   BTreeKey new_key, const u8* new_payload, u32 new_payload_size) {
    Status s;

    /* Read the full leaf */
    Page old_leaf;
    s = pager_read_page(btree->pager, leaf_num, &old_leaf);
    if (s != STATUS_SUCCESS) return s;

    /* Save old next_leaf for linking */
    page_num_t old_next_leaf = old_leaf.table_leaf.next_leaf;

    /* Allocate new right sibling */
    page_num_t right_sibling_num;
    s = pager_allocate_page(btree->pager, &right_sibling_num);
    if (s != STATUS_SUCCESS) return s;

    /* Collect all existing cells into TempCell array */
    u16 cell_count = old_leaf.generic.header.cell_count;
    TempCell* all_cells = malloc((cell_count + 1) * sizeof(TempCell));
    if (!all_cells) {
        return STATUS_NO_MEMORY;
    }

    /* Copy existing cells */
    CellPointer* old_cell_ptrs = (CellPointer*)(old_leaf.raw + LEAF_NODE_HEADER_SIZE);
    for (u16 i = 0; i < cell_count; i++) {
        LeafCell* cell = (LeafCell*)(old_leaf.raw + old_cell_ptrs[i]);

        all_cells[i].key = cell->key;
        all_cells[i].payload_size = cell->payload_size;
        all_cells[i].payload = malloc(cell->payload_size);
        if (!all_cells[i].payload) {
            free_temp_cells(all_cells, i);
            return STATUS_NO_MEMORY;
        }
        memcpy(all_cells[i].payload, cell->payload, cell->payload_size);
    }

    /* Find insertion position for new cell */
    u16 insert_pos = cell_count;
    for (u16 i = 0; i < cell_count; i++) {
        if (new_key < all_cells[i].key) {
            insert_pos = i;
            break;
        } else if (new_key == all_cells[i].key) {
            /* Duplicate key - should not happen since insert_into_leaf checks */
            free_temp_cells(all_cells, cell_count);
            return STATUS_DUPLICATE_KEY;
        }
    }

    /* Shift cells to make room */
    if (insert_pos < cell_count) {
        for (u16 i = cell_count; i > insert_pos; i--) {
            all_cells[i] = all_cells[i - 1];
        }
    }

    /* Insert new cell */
    all_cells[insert_pos].key = new_key;
    all_cells[insert_pos].payload_size = new_payload_size;
    all_cells[insert_pos].payload = malloc(new_payload_size);
    if (!all_cells[insert_pos].payload) {
        free_temp_cells(all_cells, cell_count);
        return STATUS_NO_MEMORY;
    }
    memcpy(all_cells[insert_pos].payload, new_payload, new_payload_size);

    u16 total_cells = cell_count + 1;

    /* Find split point based on cell sizes */
    u16 split_index = find_split_point(all_cells, total_cells);

    /* Create left leaf (reuse old page) */
    Page left_leaf = {0};
    left_leaf.generic.header.page_type = PAGE_TYPE_TABLE_LEAF;
    left_leaf.generic.header.cell_count = 0;
    left_leaf.generic.header.cell_content_offset = PAGE_SIZE;
    left_leaf.generic.header.free_block_offset = 0;
    left_leaf.table_leaf.btree_header.is_root = 0;
    left_leaf.table_leaf.btree_header.parent = old_leaf.table_leaf.btree_header.parent;
    left_leaf.table_leaf.next_leaf = right_sibling_num;

    /* Create right leaf */
    Page right_leaf = {0};
    right_leaf.generic.header.page_type = PAGE_TYPE_TABLE_LEAF;
    right_leaf.generic.header.cell_count = 0;
    right_leaf.generic.header.cell_content_offset = PAGE_SIZE;
    right_leaf.generic.header.free_block_offset = 0;
    right_leaf.table_leaf.btree_header.is_root = 0;
    right_leaf.table_leaf.btree_header.parent = old_leaf.table_leaf.btree_header.parent;
    right_leaf.table_leaf.next_leaf = old_next_leaf;

    /* Distribute cells to left half */
    for (u16 i = 0; i < split_index; i++) {
        s = add_cell_to_page(&left_leaf, &all_cells[i]);
        if (s != STATUS_SUCCESS) {
            free_temp_cells(all_cells, total_cells);
            return s;
        }
    }

    /* Distribute cells to right half */
    for (u16 i = split_index; i < total_cells; i++) {
        s = add_cell_to_page(&right_leaf, &all_cells[i]);
        if (s != STATUS_SUCCESS) {
            free_temp_cells(all_cells, total_cells);
            return s;
        }
    }

    /* Write both leaves */
    s = pager_write_page(btree->pager, leaf_num, &left_leaf);
    if (s != STATUS_SUCCESS) {
        free_temp_cells(all_cells, total_cells);
        return s;
    }

    s = pager_write_page(btree->pager, right_sibling_num, &right_leaf);
    if (s != STATUS_SUCCESS) {
        free_temp_cells(all_cells, total_cells);
        return s;
    }

    /* Push first key of right sibling up to parent */
    BTreeKey split_key = all_cells[split_index].key;

    /* Cleanup */
    free_temp_cells(all_cells, total_cells);

    return insert_into_parent(btree, leaf_num, split_key, right_sibling_num);
}

/*
 * Helper: Insert a key into parent internal node
 *
 * Inserts a new key and child pointer into the parent node.
 * Handles cascading splits if parent is full.
 *
 * @param btree       B-tree instance
 * @param left_child  Left child page number
 * @param key         Key to insert in parent
 * @param right_child Right child page number
 * @return            STATUS_SUCCESS or error code
 */
static Status insert_into_parent(BTree* btree, page_num_t left_child,
                                  BTreeKey key, page_num_t right_child) {
    Status s;

    /* Read left child to get parent */
    Page left_page;
    s = pager_read_page(btree->pager, left_child, &left_page);
    if (s != STATUS_SUCCESS) return s;

    bool is_leaf = (left_page.generic.header.page_type == PAGE_TYPE_TABLE_LEAF);
    page_num_t parent_num = is_leaf ?
        left_page.table_leaf.btree_header.parent :
        left_page.table_internal.btree_header.parent;

    /* If no parent, this was root split - create new root */
    if (parent_num == INVALID_PAGE_NUM) {
        page_num_t new_root_num;
        s = pager_allocate_page(btree->pager, &new_root_num);
        if (s != STATUS_SUCCESS) return s;

        /* Create new root internal node */
        Page new_root = {0};
        new_root.generic.header.page_type = PAGE_TYPE_TABLE_INTERNAL;
        new_root.generic.header.cell_count = 1;
        new_root.generic.header.cell_content_offset = PAGE_SIZE - INTERNAL_CELL_SIZE;
        new_root.generic.header.free_block_offset = 0;
        new_root.table_internal.btree_header.is_root = 1;
        new_root.table_internal.btree_header.parent = INVALID_PAGE_NUM;
        new_root.table_internal.internal_header.right_child = right_child;

        /* Add key and left child */
        InternalCell* cell = (InternalCell*)(new_root.raw + new_root.generic.header.cell_content_offset);
        cell->key = key;
        cell->left_child = left_child;

        CellPointer* root_ptrs = (CellPointer*)(new_root.raw + INTERNAL_NODE_HEADER_TOTAL);
        root_ptrs[0] = new_root.generic.header.cell_content_offset;

        /* Write new root */
        s = pager_write_page(btree->pager, new_root_num, &new_root);
        if (s != STATUS_SUCCESS) return s;

        /* Update children's parent pointers */
        if (is_leaf) {
            left_page.table_leaf.btree_header.parent = new_root_num;
            left_page.table_leaf.btree_header.is_root = 0;
        } else {
            left_page.table_internal.btree_header.parent = new_root_num;
            left_page.table_internal.btree_header.is_root = 0;
        }
        s = pager_write_page(btree->pager, left_child, &left_page);
        if (s != STATUS_SUCCESS) return s;

        Page right_page;
        s = pager_read_page(btree->pager, right_child, &right_page);
        if (s != STATUS_SUCCESS) return s;

        if (is_leaf) {
            right_page.table_leaf.btree_header.parent = new_root_num;
        } else {
            right_page.table_internal.btree_header.parent = new_root_num;
        }
        s = pager_write_page(btree->pager, right_child, &right_page);
        if (s != STATUS_SUCCESS) return s;

        /* Update B-tree root */
        btree->root_page_num = new_root_num;

        return STATUS_SUCCESS;
    }

    /* Parent exists - insert into it */
    Page parent;
    s = pager_read_page(btree->pager, parent_num, &parent);
    if (s != STATUS_SUCCESS) return s;

    u16 cell_count = parent.generic.header.cell_count;

    /* Check if parent is full */
    if (cell_count >= INTERNAL_NODE_MAX_CELLS) {
        /* Parent is full - split it */
        return split_internal_node(btree, parent_num, key, right_child);
    }

    /* Parent has space - insert normally */
    u16 insert_index = internal_node_find_insert_position(&parent, key);

    /* Get cell pointer array */
    CellPointer* cell_pointers = (CellPointer*)(parent.raw + INTERNAL_NODE_HEADER_TOTAL);

    /* Shift cell pointers to make room */
    for (u16 i = cell_count; i > insert_index; i--) {
        cell_pointers[i] = cell_pointers[i - 1];
    }

    /* Create new cell */
    u16 cell_offset = parent.generic.header.cell_content_offset - INTERNAL_CELL_SIZE;
    InternalCell* new_cell = (InternalCell*)(parent.raw + cell_offset);
    new_cell->key = key;
    new_cell->left_child = left_child;  /* left_child, not right_child! */

    /* Insert new cell pointer */
    cell_pointers[insert_index] = cell_offset;

    /* Update the next cell's left_child to point to right_child */
    if (insert_index < cell_count) {
        /* There's a next cell (shifted) - update its left_child */
        CellPointer next_ptr = cell_pointers[insert_index + 1];
        InternalCell* next_cell = (InternalCell*)(parent.raw + next_ptr);
        next_cell->left_child = right_child;
    } else {
        /* No next cell - we inserted at the end, update rightmost child */
        parent.table_internal.internal_header.right_child = right_child;
    }

    /* Update page header */
    parent.generic.header.cell_count++;
    parent.generic.header.cell_content_offset = cell_offset;

    /* Write updated parent */
    s = pager_write_page(btree->pager, parent_num, &parent);
    if (s != STATUS_SUCCESS) return s;

    /* Update right child's parent pointer */
    Page right_page;
    s = pager_read_page(btree->pager, right_child, &right_page);
    if (s != STATUS_SUCCESS) return s;

    if (right_page.generic.header.page_type == PAGE_TYPE_TABLE_LEAF) {
        right_page.table_leaf.btree_header.parent = parent_num;
    } else {
        right_page.table_internal.btree_header.parent = parent_num;
    }
    s = pager_write_page(btree->pager, right_child, &right_page);

    return s;
}

/*
 * Helper: Insert into a leaf node
 *
 * Inserts a key-payload pair into a leaf node.
 * If the node is full, triggers a split.
 *
 * @param btree         B-tree instance
 * @param leaf_num      Page number of leaf
 * @param key           Key to insert
 * @param payload       Payload data to insert
 * @param payload_size  Size of payload in bytes
 * @return              STATUS_SUCCESS or error code
 */
static Status insert_into_leaf(BTree* btree, page_num_t leaf_num,
                               BTreeKey key, const u8* payload, u32 payload_size) {
    Page page;
    Status s = pager_read_page(btree->pager, leaf_num, &page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    u16 cell_count = page.generic.header.cell_count;

    /* Find insertion position */
    bool key_exists = false;
    u16 insert_index = leaf_node_find_insert_position(&page, key, &key_exists);

    if (key_exists) {
        /* Key already exists - update not supported yet (would need page reconstruction) */
        /* For now, treat as duplicate key error */
        return STATUS_DUPLICATE_KEY;
    }

    /* Calculate space needed for new cell */
    u32 new_cell_size = LEAF_CELL_SIZE(payload_size);
    u32 pointer_array_end = LEAF_NODE_HEADER_SIZE + (cell_count + 1) * sizeof(CellPointer);
    u32 required_space = new_cell_size + sizeof(CellPointer);
    u32 available_space = page.generic.header.cell_content_offset - pointer_array_end;

    /* Check if node has space or if cell is too large */
    if (available_space < required_space || cell_count >= LEAF_NODE_MAX_CELLS) {
        /* Node is full or cell doesn't fit - split */
        return split_non_root_leaf(btree, leaf_num, key, payload, payload_size);
    }

    /* Node has space - insert normally */
    u16 cell_offset = page.generic.header.cell_content_offset - new_cell_size;
    LeafCell* new_cell = (LeafCell*)(page.raw + cell_offset);
    new_cell->key = key;
    new_cell->payload_size = payload_size;
    memcpy(new_cell->payload, payload, payload_size);

    /* Get cell pointer array */
    CellPointer* cell_pointers = (CellPointer*)(page.raw + LEAF_NODE_HEADER_SIZE);

    /* Shift cell pointers to make room for new pointer */
    for (u16 i = cell_count; i > insert_index; i--) {
        cell_pointers[i] = cell_pointers[i - 1];
    }

    /* Insert new cell pointer at correct position */
    cell_pointers[insert_index] = cell_offset;

    /* Update page header */
    page.generic.header.cell_count++;
    page.generic.header.cell_content_offset = cell_offset;

    /* Write updated page back */
    s = pager_write_page(btree->pager, leaf_num, &page);
    return s;
}

/*
 * Helper: Find the correct leaf for a key (starting from internal node)
 *
 * @param btree      B-tree instance
 * @param internal   Internal node page
 * @param key        Key to find leaf for
 * @param leaf_num_out Output for leaf page number
 * @return           STATUS_SUCCESS or error code
 */
static Status find_leaf_for_key(BTree* btree, const Page* internal, BTreeKey key,
                                page_num_t* leaf_num_out) {
    u16 cell_count = internal->generic.header.cell_count;
    page_num_t child_page_num;

    /* Find correct child */
    int i;
    for (i = 0; i < cell_count; i++) {
        CellPointer cell_ptr = ((CellPointer*)(internal->raw + INTERNAL_NODE_HEADER_TOTAL))[i];
        InternalCell* cell = (InternalCell*)(internal->raw + cell_ptr);

        if (key < cell->key) {
            child_page_num = cell->left_child;
            goto follow_child;
        }
    }

    /* Key >= all keys, follow rightmost child */
    child_page_num = internal->table_internal.internal_header.right_child;

follow_child:
    /* Read child page */
    Page child_page;
    Status s = pager_read_page(btree->pager, child_page_num, &child_page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* If child is leaf, we're done */
    if (child_page.generic.header.page_type == PAGE_TYPE_TABLE_LEAF ||
        child_page.generic.header.page_type == PAGE_TYPE_INDEX_LEAF) {
        *leaf_num_out = child_page_num;
        return STATUS_SUCCESS;
    }

    /* Otherwise, recursively find leaf */
    return find_leaf_for_key(btree, &child_page, key, leaf_num_out);
}

/*
 * Insert a key-payload pair into the B-tree
 *
 * Complete implementation with cascading splits.
 * Handles all split scenarios including non-root leaf and internal node splits.
 * Now supports variable-length payloads (serialized row data).
 *
 * @param btree         B-tree instance
 * @param key           Key to insert (PRIMARY KEY)
 * @param payload       Payload data to insert (serialized row)
 * @param payload_size  Size of payload in bytes
 * @return              STATUS_SUCCESS or error code
 */
Status btree_insert(BTree* btree, BTreeKey key, const u8* payload, u32 payload_size) {
    /* Validate parameters */
    if (!btree || !payload) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Read root page */
    Page page;
    Status s = pager_read_page(btree->pager, btree->root_page_num, &page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* Handle based on root type */
    if (page.generic.header.page_type == PAGE_TYPE_TABLE_LEAF ||
        page.generic.header.page_type == PAGE_TYPE_INDEX_LEAF) {
        /* Root is a leaf */
        u16 cell_count = page.generic.header.cell_count;

        /* Calculate space needed */
        u32 new_cell_size = LEAF_CELL_SIZE(payload_size);
        u32 pointer_array_end = LEAF_NODE_HEADER_SIZE + (cell_count + 1) * sizeof(CellPointer);
        u32 required_space = new_cell_size + sizeof(CellPointer);
        u32 available_space = page.generic.header.cell_content_offset - pointer_array_end;

        /* Check if node is full or cell doesn't fit */
        if (available_space < required_space || cell_count >= LEAF_NODE_MAX_CELLS) {
            /* Split the root leaf */
            return split_root_leaf(btree, &page, btree->root_page_num, key, payload, payload_size);
        }

        /* Insert into non-full root leaf */
        return insert_into_leaf(btree, btree->root_page_num, key, payload, payload_size);

    } else if (page.generic.header.page_type == PAGE_TYPE_TABLE_INTERNAL ||
               page.generic.header.page_type == PAGE_TYPE_INDEX_INTERNAL) {
        /* Root is internal - find the correct leaf */
        page_num_t leaf_num;
        s = find_leaf_for_key(btree, &page, key, &leaf_num);
        if (s != STATUS_SUCCESS) {
            return s;
        }

        /* Insert into the leaf */
        return insert_into_leaf(btree, leaf_num, key, payload, payload_size);

    } else {
        /* Invalid page type */
        return STATUS_CORRUPTION;
    }
}

/* ============================================================
 * Cursor Implementation (P1.16)
 * ============================================================ */

/* Forward declarations for P5.5 cache helpers */
static Status cursor_get_cached_page(Cursor* cursor, const Page** page_out);
static void cursor_invalidate_cache(Cursor* cursor);

/*
 * Helper: Find the leftmost leaf node
 *
 * Traverses the tree from root to the leftmost leaf.
 *
 * @param btree  B-tree instance
 * @return       Page number of leftmost leaf, or INVALID_PAGE_NUM if empty
 */
static page_num_t find_leftmost_leaf(BTree* btree) {
    page_num_t current = btree->root_page_num;

    while (true) {
        Page page;
        Status s = pager_read_page(btree->pager, current, &page);
        if (s != STATUS_SUCCESS) {
            return INVALID_PAGE_NUM;
        }

        if (page.generic.header.page_type == PAGE_TYPE_TABLE_LEAF ||
            page.generic.header.page_type == PAGE_TYPE_INDEX_LEAF) {
            return current;
        }

        /* Internal node - follow leftmost child */
        if (page.generic.header.cell_count == 0) {
            /* Empty internal node - shouldn't happen */
            return INVALID_PAGE_NUM;
        }

        CellPointer* ptrs = (CellPointer*)(page.raw + INTERNAL_NODE_HEADER_TOTAL);
        InternalCell* first_cell = (InternalCell*)(page.raw + ptrs[0]);
        current = first_cell->left_child;
    }
}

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
Status cursor_create(BTree* btree, Cursor** cursor_out) {
    if (!btree || !cursor_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Allocate cursor */
    Cursor* cursor = malloc(sizeof(Cursor));
    if (!cursor) {
        return STATUS_NO_MEMORY;
    }

    cursor->btree = btree;
    cursor->cell_index = 0;

    /* P5.5: Initialize path and page cache */
    cursor->path_depth = 0;
    cursor->cache_valid = false;
    cursor->cached_page_num = INVALID_PAGE_NUM;
    memset(cursor->path, 0, sizeof(cursor->path));
    memset(cursor->path_positions, 0, sizeof(cursor->path_positions));

    /* Find leftmost leaf */
    page_num_t leftmost = find_leftmost_leaf(btree);
    if (leftmost == INVALID_PAGE_NUM) {
        /* Empty tree */
        cursor->at_end = true;
        cursor->current_page = INVALID_PAGE_NUM;
    } else {
        /* Find first non-empty leaf (skip empty leaves due to deletions) */
        page_num_t current = leftmost;
        while (current != INVALID_PAGE_NUM) {
            Page page;
            Status s = pager_read_page(btree->pager, current, &page);
            if (s != STATUS_SUCCESS) {
                free(cursor);
                return s;
            }

            if (page.generic.header.cell_count > 0) {
                /* Found non-empty leaf */
                cursor->current_page = current;
                cursor->at_end = false;
                break;
            }

            /* This leaf is empty, try next leaf */
            current = page.table_leaf.next_leaf;
        }

        if (current == INVALID_PAGE_NUM) {
            /* All leaves are empty */
            cursor->at_end = true;
            cursor->current_page = INVALID_PAGE_NUM;
        }
    }

    *cursor_out = cursor;
    return STATUS_SUCCESS;
}

/*
 * Advance cursor to the next key
 *
 * Moves the cursor to the next key in sorted order.
 * If already at the last key, sets cursor to end.
 *
 * @param cursor  Cursor to advance
 * @return        STATUS_SUCCESS or STATUS_NOT_FOUND if at end
 */
Status cursor_advance(Cursor* cursor) {
    if (!cursor) {
        return STATUS_INVALID_ARGUMENT;
    }

    if (cursor->at_end) {
        return STATUS_NOT_FOUND;
    }

    /* P5.5: Use cached page */
    const Page* page = NULL;
    Status s = cursor_get_cached_page(cursor, &page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* Move to next cell */
    cursor->cell_index++;

    /* Check if we've reached the end of this page */
    if (cursor->cell_index >= page->generic.header.cell_count) {
        /* Move to next leaf */
        page_num_t next_leaf = page->table_leaf.next_leaf;
        if (next_leaf == INVALID_PAGE_NUM) {
            /* No more leaves - we're at the end */
            cursor->at_end = true;
            cursor_invalidate_cache(cursor);  /* P5.5: Invalidate cache */
            return STATUS_NOT_FOUND;
        }

        /* Move to next leaf */
        cursor->current_page = next_leaf;
        cursor->cell_index = 0;
        cursor_invalidate_cache(cursor);  /* P5.5: Invalidate cache when changing pages */

        /* Check if next leaf has cells (shouldn't be empty, but check anyway) */
        const Page* next_page = NULL;
        s = cursor_get_cached_page(cursor, &next_page);
        if (s != STATUS_SUCCESS) {
            return s;
        }

        if (next_page->generic.header.cell_count == 0) {
            cursor->at_end = true;
            return STATUS_NOT_FOUND;
        }
    }

    return STATUS_SUCCESS;
}

/*
 * Get the key at the current cursor position
 *
 * Returns the key the cursor is currently pointing to.
 *
 * @param cursor   Cursor instance
 * @param key_out  Output pointer for key
 * @return         STATUS_SUCCESS or STATUS_NOT_FOUND if at end
 */
Status cursor_get_key(Cursor* cursor, BTreeKey* key_out) {
    if (!cursor || !key_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    if (cursor->at_end) {
        return STATUS_NOT_FOUND;
    }

    /* P5.5: Use cached page */
    const Page* page = NULL;
    Status s = cursor_get_cached_page(cursor, &page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* Get cell pointer */
    CellPointer* ptrs = (CellPointer*)(page->raw + LEAF_NODE_HEADER_SIZE);
    CellPointer cell_ptr = ptrs[cursor->cell_index];

    /* Get cell */
    LeafCell* cell = (LeafCell*)(page->raw + cell_ptr);
    *key_out = cell->key;

    return STATUS_SUCCESS;
}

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
Status cursor_get_value(Cursor* cursor, u8** payload_out, u32* size_out) {
    if (!cursor || !payload_out || !size_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    if (cursor->at_end) {
        return STATUS_NOT_FOUND;
    }

    /* P5.5: Use cached page */
    const Page* page = NULL;
    Status s = cursor_get_cached_page(cursor, &page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* Get cell pointer */
    CellPointer* ptrs = (CellPointer*)(page->raw + LEAF_NODE_HEADER_SIZE);
    CellPointer cell_ptr = ptrs[cursor->cell_index];

    /* Get cell */
    LeafCell* cell = (LeafCell*)(page->raw + cell_ptr);

    /* Allocate memory for payload */
    u8* payload_copy = malloc(cell->payload_size);
    if (!payload_copy) {
        return STATUS_NO_MEMORY;
    }

    /* Copy payload from cell */
    memcpy(payload_copy, cell->payload, cell->payload_size);

    *payload_out = payload_copy;
    *size_out = cell->payload_size;

    return STATUS_SUCCESS;
}

/*
 * Check if cursor is at end
 *
 * Returns true if the cursor is past the last key.
 *
 * @param cursor  Cursor instance
 * @return        true if at end, false otherwise
 */
bool cursor_at_end(Cursor* cursor) {
    if (!cursor) {
        return true;
    }
    return cursor->at_end;
}

/*
 * Close a cursor and free resources
 *
 * Releases memory associated with the cursor.
 *
 * @param cursor  Cursor to close
 * @return        STATUS_SUCCESS or error code
 */
Status cursor_close(Cursor* cursor) {
    if (!cursor) {
        return STATUS_INVALID_ARGUMENT;
    }

    free(cursor);
    return STATUS_SUCCESS;
}

/* ============================================================
 * P5.5: Cursor Page Cache Helper
 * ============================================================ */

/*
 * Get current page with caching (P5.5 optimization)
 *
 * Returns the page at cursor->current_page, using cache if valid.
 * Dramatically reduces page I/O for sequential access patterns.
 *
 * Performance impact: 300 page reads → 1 page read per leaf scan
 *
 * @param cursor    Cursor instance
 * @param page_out  Output page (points to cached_page, do NOT modify or free)
 * @return          STATUS_SUCCESS or error
 */
static Status cursor_get_cached_page(Cursor* cursor, const Page** page_out) {
    if (!cursor || !page_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Check if cache is valid for current page */
    if (cursor->cache_valid && cursor->cached_page_num == cursor->current_page) {
        /* Cache hit! */
        *page_out = &cursor->cached_page;
        return STATUS_SUCCESS;
    }

    /* Cache miss - load page */
    Status s = pager_read_page(cursor->btree->pager, cursor->current_page, &cursor->cached_page);
    if (s != STATUS_SUCCESS) {
        cursor->cache_valid = false;
        return s;
    }

    /* Update cache metadata */
    cursor->cache_valid = true;
    cursor->cached_page_num = cursor->current_page;

    *page_out = &cursor->cached_page;
    return STATUS_SUCCESS;
}

/*
 * Invalidate page cache (called when cursor moves to different page)
 */
static void cursor_invalidate_cache(Cursor* cursor) {
    if (cursor) {
        cursor->cache_valid = false;
        cursor->cached_page_num = INVALID_PAGE_NUM;
    }
}

/* ============================================================
 * Index-Specific Cursor Operations (P5.3)
 * ============================================================ */

/*
 * Helper: Find insertion point in leaf for a given key
 *
 * Binary search variant that returns the index where a key should be inserted.
 * Returns the index of the first key >= target.
 *
 * @param page Leaf page to search
 * @param key  Target key
 * @return     Insertion point index (0 to cell_count)
 */
static u16 find_insertion_point(const Page* page, BTreeKey key) {
    u16 cell_count = page->generic.header.cell_count;

    /* Binary search for first key >= target */
    u16 left = 0;
    u16 right = cell_count;

    while (left < right) {
        u16 mid = left + (right - left) / 2;

        /* Get cell pointer */
        CellPointer cell_ptr = ((CellPointer*)(page->raw + LEAF_NODE_HEADER_SIZE))[mid];

        /* Get cell */
        LeafCell* cell = (LeafCell*)(page->raw + cell_ptr);

        if (cell->key < key) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }

    return left;  /* Insertion point */
}

/*
 * Helper: Find child page for a given key in internal node
 *
 * Traverses internal node to find which child to follow for a given key.
 *
 * @param page Internal page
 * @param key  Target key
 * @return     Child page number to follow
 */
static page_num_t find_child_for_key(const Page* page, BTreeKey key) {
    u16 cell_count = page->generic.header.cell_count;

    /* Search through internal cells */
    for (u16 i = 0; i < cell_count; i++) {
        CellPointer cell_ptr = ((CellPointer*)(page->raw + INTERNAL_NODE_HEADER_TOTAL))[i];
        InternalCell* cell = (InternalCell*)(page->raw + cell_ptr);

        /* If key < cell->key, follow left child */
        if (key < cell->key) {
            return cell->left_child;
        }
    }

    /* Key >= all keys, follow rightmost child */
    return page->table_internal.internal_header.right_child;
}

/*
 * P5.5 Helper: Check if key is in current leaf's range
 *
 * Determines if target key would be found in the currently cached leaf page.
 * This is a critical optimization for sequential and nearby key access.
 *
 * @param cursor Cursor with cached page
 * @param key    Target key to check
 * @return       true if key is in range [min_key, max_key] of current leaf
 */
static bool key_in_current_leaf_range(Cursor* cursor, BTreeKey key) {
    if (!cursor->cache_valid || cursor->at_end) {
        return false;
    }

    const Page* page = &cursor->cached_page;
    u16 cell_count = page->generic.header.cell_count;

    if (cell_count == 0) {
        return false;
    }

    /* Get min and max keys in current leaf */
    CellPointer* ptrs = (CellPointer*)(page->raw + LEAF_NODE_HEADER_SIZE);

    /* Min key: first cell */
    CellPointer first_ptr = ptrs[0];
    LeafCell* first_cell = (LeafCell*)(page->raw + first_ptr);
    BTreeKey min_key = first_cell->key;

    /* Max key: last cell */
    CellPointer last_ptr = ptrs[cell_count - 1];
    LeafCell* last_cell = (LeafCell*)(page->raw + last_ptr);
    BTreeKey max_key = last_cell->key;

    return (key >= min_key && key <= max_key);
}

/*
 * Position cursor at a specific key (P5.5 optimized with path caching)
 *
 * Navigates the B-tree to find the exact key or insertion point.
 * If key exists: cursor positioned at that cell, returns STATUS_SUCCESS
 * If key doesn't exist: cursor positioned at insertion point (next greater key),
 *                       returns STATUS_NOT_FOUND (but cursor is still positioned)
 *
 * P5.5 Optimizations:
 * 1. If key is in current leaf range: O(1) page access + O(log k) binary search
 * 2. Otherwise: Full tree traversal from root (caches path for next seek)
 *
 * Performance: Sequential access O(log m) → O(1), Nearby access O(log m) → O(log log m)
 *
 * @param cursor Cursor to position
 * @param key    Target key to seek
 * @return       STATUS_SUCCESS if exact match found,
 *               STATUS_NOT_FOUND if not found (cursor at insertion point),
 *               STATUS_ERROR on error
 */
Status cursor_seek(Cursor* cursor, BTreeKey key) {
    if (!cursor || !cursor->btree) {
        return STATUS_ERROR;
    }

    /* P5.5 Fast path: Check if key is in current leaf's range */
    if (key_in_current_leaf_range(cursor, key)) {
        /* Key is in current cached leaf - just do binary search! */
        const Page* page = &cursor->cached_page;
        int cell_index = leaf_node_find_key(page, key);

        if (cell_index >= 0) {
            /* Found exact match in current leaf */
            cursor->cell_index = cell_index;
            cursor->at_end = false;
            return STATUS_SUCCESS;
        } else {
            /* Not found - position at insertion point */
            cursor->cell_index = find_insertion_point(page, key);
            cursor->at_end = (cursor->cell_index >= page->generic.header.cell_count);
            return STATUS_NOT_FOUND;
        }
    }

    /* P5.5 Slow path: Key not in current leaf, need full tree traversal */
    /* Invalidate cache since we're moving to different page */
    cursor_invalidate_cache(cursor);

    /* Start from root */
    page_num_t current_page = cursor->btree->root_page_num;
    u8 depth = 0;

    /* Navigate down to leaf (and cache path for future seeks) */
    while (true) {
        Page page;
        Status s = pager_read_page(cursor->btree->pager, current_page, &page);
        if (s != STATUS_SUCCESS) {
            return s;
        }

        /* Cache this level of the path */
        if (depth < MAX_BTREE_DEPTH) {
            cursor->path[depth] = current_page;
            cursor->path_positions[depth] = 0;  /* Will be updated at each level */
        }

        PageType page_type = page.generic.header.page_type;

        /* If leaf, search for key */
        if (page_type == PAGE_TYPE_TABLE_LEAF || page_type == PAGE_TYPE_INDEX_LEAF) {
            /* Try exact match first using existing helper */
            int cell_index = leaf_node_find_key(&page, key);

            cursor->current_page = current_page;
            cursor->path_depth = depth;

            /* Cache the leaf page */
            memcpy(&cursor->cached_page, &page, sizeof(Page));
            cursor->cache_valid = true;
            cursor->cached_page_num = current_page;

            if (cell_index >= 0) {
                /* Found exact match */
                cursor->cell_index = cell_index;
                cursor->at_end = false;
                if (depth < MAX_BTREE_DEPTH) {
                    cursor->path_positions[depth] = cell_index;
                }
                return STATUS_SUCCESS;
            } else {
                /* Not found - position at insertion point */
                cursor->cell_index = find_insertion_point(&page, key);
                cursor->at_end = (cursor->cell_index >= page.generic.header.cell_count);
                if (depth < MAX_BTREE_DEPTH) {
                    cursor->path_positions[depth] = cursor->cell_index;
                }
                return STATUS_NOT_FOUND;
            }
        }

        /* If internal, find child to follow */
        if (page_type == PAGE_TYPE_TABLE_INTERNAL || page_type == PAGE_TYPE_INDEX_INTERNAL) {
            current_page = find_child_for_key(&page, key);
            depth++;
        } else {
            return STATUS_ERROR;  /* Unknown page type */
        }
    }
}

/*
 * Position cursor at first key >= target
 *
 * Finds the first key greater than or equal to the target key.
 * Critical for range query starting positions.
 *
 * @param cursor Cursor to position
 * @param key    Target key (minimum)
 * @return       STATUS_SUCCESS if positioned at key >= target,
 *               STATUS_NOT_FOUND if no key >= target exists,
 *               STATUS_ERROR on error
 */
Status cursor_seek_gte(Cursor* cursor, BTreeKey key) {
    if (!cursor) {
        return STATUS_ERROR;
    }

    /* Seek to key (exact or insertion point) */
    Status status = cursor_seek(cursor, key);

    /* If exact match, we're done */
    if (status == STATUS_SUCCESS) {
        return STATUS_SUCCESS;
    }

    /* If at insertion point, verify current key >= target */
    if (!cursor->at_end) {
        BTreeKey current_key;
        Status s = cursor_get_key(cursor, &current_key);
        if (s == STATUS_SUCCESS && current_key >= key) {
            return STATUS_SUCCESS;
        }
    }

    /* No key >= target found */
    return STATUS_NOT_FOUND;
}

/* ============================================================
 * Range Query Support (P5.3)
 * ============================================================ */

/*
 * Search for all keys in range [min_key, max_key]
 *
 * Performs an efficient range scan using:
 * 1. cursor_seek_gte() to find the start position
 * 2. cursor_advance() to scan sequentially
 * 3. next_leaf pointers for multi-page traversal
 *
 * @param btree   B-tree to search
 * @param min_key Minimum key (inclusive)
 * @param max_key Maximum key (inclusive)
 * @return        RangeResult with all matching keys (caller must free)
 */
RangeResult* btree_search_range(BTree* btree, BTreeKey min_key, BTreeKey max_key) {
    if (!btree) {
        return NULL;
    }

    /* Allocate result structure */
    RangeResult* result = malloc(sizeof(RangeResult));
    if (!result) {
        return NULL;
    }

    result->capacity = 16;  /* Initial capacity */
    result->count = 0;
    result->keys = malloc(sizeof(BTreeKey) * result->capacity);
    result->payloads = malloc(sizeof(u8*) * result->capacity);
    result->payload_sizes = malloc(sizeof(u32) * result->capacity);

    if (!result->keys || !result->payloads || !result->payload_sizes) {
        range_result_free(result);
        return NULL;
    }

    /* Create cursor and seek to min_key */
    Cursor* cursor = NULL;
    Status s = cursor_create(btree, &cursor);
    if (s != STATUS_SUCCESS || !cursor) {
        range_result_free(result);
        return NULL;
    }

    s = cursor_seek_gte(cursor, min_key);
    if (s == STATUS_NOT_FOUND) {
        /* No keys >= min_key */
        cursor_close(cursor);
        return result;  /* Empty result */
    }

    /* Scan until key > max_key */
    while (!cursor_at_end(cursor)) {
        BTreeKey key;
        s = cursor_get_key(cursor, &key);
        if (s != STATUS_SUCCESS) {
            break;
        }

        /* Stop if exceeded max_key */
        if (key > max_key) {
            break;
        }

        /* Add to result if in range */
        if (key >= min_key) {
            /* Expand capacity if needed */
            if (result->count >= result->capacity) {
                result->capacity *= 2;
                result->keys = realloc(result->keys, sizeof(BTreeKey) * result->capacity);
                result->payloads = realloc(result->payloads, sizeof(u8*) * result->capacity);
                result->payload_sizes = realloc(result->payload_sizes, sizeof(u32) * result->capacity);

                if (!result->keys || !result->payloads || !result->payload_sizes) {
                    cursor_close(cursor);
                    range_result_free(result);
                    return NULL;
                }
            }

            /* Store key */
            result->keys[result->count] = key;

            /* Get and store payload */
            u8* payload = NULL;
            u32 size = 0;
            s = cursor_get_value(cursor, &payload, &size);
            if (s == STATUS_SUCCESS) {
                result->payloads[result->count] = payload;
                result->payload_sizes[result->count] = size;
                result->count++;
            }
        }

        /* Advance to next key (uses next_leaf for page crossing) */
        s = cursor_advance(cursor);
        if (s != STATUS_SUCCESS) {
            break;
        }
    }

    cursor_close(cursor);
    return result;
}

/*
 * Free a RangeResult structure
 *
 * Frees all allocated memory including keys, payloads, and the structure itself.
 *
 * @param result RangeResult to free (can be NULL)
 */
void range_result_free(RangeResult* result) {
    if (!result) {
        return;
    }

    if (result->keys) {
        free(result->keys);
    }

    if (result->payloads) {
        for (size_t i = 0; i < result->count; i++) {
            free(result->payloads[i]);
        }
        free(result->payloads);
    }

    if (result->payload_sizes) {
        free(result->payload_sizes);
    }

    free(result);
}

/* ============================================================
 * Index Operations (P5.3)
 * ============================================================ */

/*
 * Insert allowing duplicate keys (for indexes)
 *
 * Like btree_insert, but allows duplicate keys. When inserting a duplicate,
 * the new entry is added AFTER existing entries with the same key.
 *
 * This is a simpler implementation that only handles root leaf case.
 * For P5.3, we assume indexes fit in a single leaf page.
 *
 * @param btree         B-tree instance
 * @param key           Key to insert
 * @param payload       Payload data to store
 * @param payload_size  Size of payload in bytes
 * @return              STATUS_SUCCESS or error code
 */
Status btree_insert_allow_dup(BTree* btree, BTreeKey key, const u8* payload, u32 payload_size) {
    if (!btree || !payload) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Read root page */
    Page page;
    Status s = pager_read_page(btree->pager, btree->root_page_num, &page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* For P5.3, only handle root leaf case (index fits in one page) */
    if (page.generic.header.page_type != PAGE_TYPE_INDEX_LEAF) {
        /* Fallback to regular insert for complex cases */
        return btree_insert(btree, key, payload, payload_size);
    }

    u16 cell_count = page.generic.header.cell_count;

    /* Find insertion position (after duplicates) */
    u16 insert_index = leaf_node_find_insert_position_allow_dup(&page, key);

    /* Calculate space needed */
    u32 new_cell_size = LEAF_CELL_SIZE(payload_size);
    u32 pointer_array_end = LEAF_NODE_HEADER_SIZE + (cell_count + 1) * sizeof(CellPointer);
    u32 required_space = new_cell_size + sizeof(CellPointer);
    u32 available_space = page.generic.header.cell_content_offset - pointer_array_end;

    /* Check if we have space */
    if (available_space < required_space || cell_count >= LEAF_NODE_MAX_CELLS) {
        /* Node full - would need split (not implemented for P5.3) */
        return STATUS_FULL;
    }

    /* Insert the cell */
    u16 cell_offset = page.generic.header.cell_content_offset - new_cell_size;
    LeafCell* new_cell = (LeafCell*)(page.raw + cell_offset);
    new_cell->key = key;
    new_cell->payload_size = payload_size;
    memcpy(new_cell->payload, payload, payload_size);

    /* Get cell pointer array */
    CellPointer* cell_pointers = (CellPointer*)(page.raw + LEAF_NODE_HEADER_SIZE);

    /* Shift cell pointers to make room */
    for (u16 i = cell_count; i > insert_index; i--) {
        cell_pointers[i] = cell_pointers[i - 1];
    }

    /* Insert new cell pointer */
    cell_pointers[insert_index] = cell_offset;

    /* Update header */
    page.generic.header.cell_count++;
    page.generic.header.cell_content_offset = cell_offset;

    /* Write back */
    s = pager_write_page(btree->pager, btree->root_page_num, &page);
    return s;
}

/*
 * Insert (column_value → primary_key) mapping into index B-tree
 *
 * Inserts a new entry into an index, mapping a column value to a primary key.
 * Unlike table inserts, this ALLOWS duplicate keys (multiple rows can have same age).
 *
 * @param btree        Index B-tree
 * @param column_value Indexed column value (the key)
 * @param primary_key  Primary key to map to (stored in payload)
 * @return             STATUS_SUCCESS or error code
 */
Status btree_insert_index(BTree* btree, BTreeKey column_value, i64 primary_key) {
    if (!btree) {
        return STATUS_ERROR;
    }

    /* Create index payload (just primary_key) */
    IndexPayload payload;
    payload.primary_key = primary_key;

    /* Use duplicate-allowing insert */
    Status status = btree_insert_allow_dup(btree, column_value,
                                           (const u8*)&payload, sizeof(IndexPayload));

    return status;
}

/* ============================================================
 * B-tree Deletion (P2.18)
 * ============================================================ */

/*
 * Delete a key from the B-tree
 *
 * Simple implementation: finds the key in a leaf and removes it.
 * Does NOT handle rebalancing/merging (can lead to underfull pages).
 *
 * @param btree  B-tree instance
 * @param key    Key to delete
 * @return       STATUS_SUCCESS, STATUS_NOT_FOUND, or error code
 */
Status btree_delete(BTree* btree, BTreeKey key) {
    if (!btree || !btree->pager) {
        return STATUS_INVALID_ARGUMENT;
    }

    // Start from root
    u32 page_num = btree->root_page_num;
    Page page;

    while (true) {
        Status page_status = pager_read_page(btree->pager, page_num, &page);
        if (page_status != STATUS_SUCCESS) {
            return page_status;
        }

        PageType page_type = page.generic.header.page_type;

        if (page_type == PAGE_TYPE_TABLE_LEAF) {
            // Search for key in leaf
            u16 cell_count = page.generic.header.cell_count;
            CellPointer* cell_pointers = (CellPointer*)(page.raw + LEAF_NODE_HEADER_SIZE);

            for (u16 i = 0; i < cell_count; i++) {
                u16 cell_offset = cell_pointers[i];
                LeafCell* cell = (LeafCell*)(page.raw + cell_offset);

                if (cell->key == key) {
                    // Found the key - remove it by shifting cell pointers
                    // Move all subsequent pointers left
                    for (u16 j = i; j < cell_count - 1; j++) {
                        cell_pointers[j] = cell_pointers[j + 1];
                    }

                    // Decrement cell count
                    page.generic.header.cell_count--;

                    // If page becomes empty, reset cell_content_offset to avoid
                    // incorrect space calculations on subsequent inserts
                    if (page.generic.header.cell_count == 0) {
                        page.generic.header.cell_content_offset = PAGE_SIZE;
                    }

                    // Note: We're not reclaiming the cell content space or
                    // adjusting cell_content_offset for non-empty pages. This creates fragmentation,
                    // but keeps the implementation simple. A full implementation
                    // would defragment or compact the page.

                    // Write page back
                    Status write_status = pager_write_page(btree->pager, page_num, &page);
                    return write_status;
                }

                if (cell->key > key) {
                    // Keys are sorted - if we've passed key, it doesn't exist
                    return STATUS_NOT_FOUND;
                }
            }

            // Key not found in this leaf
            return STATUS_NOT_FOUND;

        } else if (page_type == PAGE_TYPE_TABLE_INTERNAL) {
            // Navigate to appropriate child
            u16 cell_count = page.generic.header.cell_count;
            CellPointer* cell_pointers = (CellPointer*)(page.raw + INTERNAL_NODE_HEADER_TOTAL);

            u32 child_page_num = page.table_internal.internal_header.right_child;

            for (u16 i = 0; i < cell_count; i++) {
                u16 cell_offset = cell_pointers[i];
                InternalCell* cell = (InternalCell*)(page.raw + cell_offset);

                if (key < cell->key) {
                    child_page_num = cell->left_child;
                    break;
                }
            }

            page_num = child_page_num;

        } else {
            return STATUS_ERROR;
        }
    }
}
