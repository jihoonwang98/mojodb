/*
 * MojoDB B-tree Implementation
 *
 * Implements a B-tree data structure for efficient key-value storage
 * with logarithmic search, insertion, and deletion.
 */

#include "btree.h"
#include <stdlib.h>
#include <string.h>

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

    /* Write root page to disk */
    s = pager_write_page(pager, root_page, &page);
    if (s != STATUS_SUCCESS) {
        /* Note: Ideally we should free the allocated page here,
         * but for simplicity we'll let it leak. In a production system,
         * we'd call pager_free_page(). */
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

    /* Binary search through cell pointers */
    int left = 0;
    int right = cell_count - 1;

    while (left <= right) {
        int mid = left + (right - left) / 2;

        /* Get cell pointer */
        CellPointer cell_ptr = ((CellPointer*)(page->raw + LEAF_NODE_HEADER_SIZE))[mid];

        /* Get cell */
        LeafCell* cell = (LeafCell*)(page->raw + cell_ptr);

        if (cell->key == key) {
            return mid;  /* Found! */
        } else if (cell->key < key) {
            left = mid + 1;  /* Search right half */
        } else {
            right = mid - 1;  /* Search left half */
        }
    }

    return -1;  /* Not found */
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
static Status internal_node_search(BTree* btree, const Page* page, BTreeKey key, BTreeValue* value_out) {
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

        /* Get cell and return value */
        LeafCell* cell = (LeafCell*)(child_page.raw + cell_ptr);
        *value_out = cell->value;
        return STATUS_SUCCESS;
    } else {
        /* Continue searching in internal node */
        return internal_node_search(btree, &child_page, key, value_out);
    }
}

/*
 * Search for a key in the B-tree
 *
 * Traverses the tree from root to leaf, using binary search at each level.
 * Returns the value associated with the key if found.
 *
 * @param btree      B-tree instance
 * @param key        Key to search for
 * @param value_out  Output pointer for value (if found)
 * @return           STATUS_SUCCESS if found, STATUS_NOT_FOUND if not found
 */
Status btree_search(BTree* btree, BTreeKey key, BTreeValue* value_out) {
    /* Validate parameters */
    if (!btree || !value_out) {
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

        /* Get cell and return value */
        LeafCell* cell = (LeafCell*)(page.raw + cell_ptr);
        *value_out = cell->value;
        return STATUS_SUCCESS;

    } else if (page.generic.header.page_type == PAGE_TYPE_TABLE_INTERNAL) {
        /* Search in internal node (recursive) */
        return internal_node_search(btree, &page, key, value_out);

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
 * Helper: Split a full root leaf node
 *
 * When the root is a leaf and it's full, we need to split it.
 * This creates a new internal root and two leaf children.
 *
 * @param btree     B-tree instance
 * @param old_root  Full root leaf page
 * @param old_root_num  Page number of old root
 * @param new_key   Key to insert
 * @param new_value Value to insert
 * @return          STATUS_SUCCESS or error code
 */
static Status split_root_leaf(BTree* btree, Page* old_root, page_num_t old_root_num,
                              BTreeKey new_key, BTreeValue new_value) {
    Status s;

    /* Allocate new pages */
    page_num_t new_root_num, right_leaf_num;

    s = pager_allocate_page(btree->pager, &new_root_num);
    if (s != STATUS_SUCCESS) return s;

    s = pager_allocate_page(btree->pager, &right_leaf_num);
    if (s != STATUS_SUCCESS) return s;

    /* Create temporary array to hold all keys + new key */
    LeafCell all_cells[LEAF_NODE_MAX_CELLS + 1];
    u16 total_cells = 0;

    /* Copy existing cells from old root */
    CellPointer* old_cell_ptrs = (CellPointer*)(old_root->raw + LEAF_NODE_HEADER_SIZE);
    for (u16 i = 0; i < LEAF_NODE_MAX_CELLS; i++) {
        LeafCell* cell = (LeafCell*)(old_root->raw + old_cell_ptrs[i]);
        all_cells[total_cells++] = *cell;
    }

    /* Insert new key in sorted position */
    u16 insert_pos = total_cells;
    for (u16 i = 0; i < total_cells; i++) {
        if (new_key < all_cells[i].key) {
            insert_pos = i;
            break;
        } else if (new_key == all_cells[i].key) {
            /* Update existing key */
            all_cells[i].value = new_value;
            insert_pos = total_cells; /* Signal no insert needed */
            break;
        }
    }

    if (insert_pos < total_cells) {
        /* Shift cells to make room */
        for (u16 i = total_cells; i > insert_pos; i--) {
            all_cells[i] = all_cells[i - 1];
        }
        all_cells[insert_pos].key = new_key;
        all_cells[insert_pos].value = new_value;
        total_cells++;
    }

    /* Split point: half the cells */
    u16 split_index = total_cells / 2;

    /* Create left leaf (reuse old root page) */
    Page left_leaf = {0};
    left_leaf.generic.header.page_type = PAGE_TYPE_TABLE_LEAF;
    left_leaf.generic.header.cell_count = 0;
    left_leaf.generic.header.cell_content_offset = PAGE_SIZE;
    left_leaf.generic.header.free_block_offset = 0;
    left_leaf.table_leaf.btree_header.is_root = 0;
    left_leaf.table_leaf.btree_header.parent = new_root_num;

    /* Create right leaf */
    Page right_leaf = {0};
    right_leaf.generic.header.page_type = PAGE_TYPE_TABLE_LEAF;
    right_leaf.generic.header.cell_count = 0;
    right_leaf.generic.header.cell_content_offset = PAGE_SIZE;
    right_leaf.generic.header.free_block_offset = 0;
    right_leaf.table_leaf.btree_header.is_root = 0;
    right_leaf.table_leaf.btree_header.parent = new_root_num;

    /* Distribute cells */
    CellPointer* left_ptrs = (CellPointer*)(left_leaf.raw + LEAF_NODE_HEADER_SIZE);
    CellPointer* right_ptrs = (CellPointer*)(right_leaf.raw + LEAF_NODE_HEADER_SIZE);

    /* Left half */
    for (u16 i = 0; i < split_index; i++) {
        u16 offset = left_leaf.generic.header.cell_content_offset - LEAF_CELL_SIZE;
        LeafCell* cell = (LeafCell*)(left_leaf.raw + offset);
        *cell = all_cells[i];
        left_ptrs[left_leaf.generic.header.cell_count++] = offset;
        left_leaf.generic.header.cell_content_offset = offset;
    }

    /* Right half */
    for (u16 i = split_index; i < total_cells; i++) {
        u16 offset = right_leaf.generic.header.cell_content_offset - LEAF_CELL_SIZE;
        LeafCell* cell = (LeafCell*)(right_leaf.raw + offset);
        *cell = all_cells[i];
        right_ptrs[right_leaf.generic.header.cell_count++] = offset;
        right_leaf.generic.header.cell_content_offset = offset;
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
    if (s != STATUS_SUCCESS) return s;

    s = pager_write_page(btree->pager, right_leaf_num, &right_leaf);
    if (s != STATUS_SUCCESS) return s;

    s = pager_write_page(btree->pager, new_root_num, &new_root);
    if (s != STATUS_SUCCESS) return s;

    /* Update B-tree root */
    btree->root_page_num = new_root_num;

    return STATUS_SUCCESS;
}

/*
 * Helper: Insert into a leaf node (non-full)
 *
 * @param btree      B-tree instance
 * @param leaf_num   Page number of leaf
 * @param key        Key to insert
 * @param value      Value to insert
 * @return           STATUS_SUCCESS or error code
 */
static Status insert_into_leaf(BTree* btree, page_num_t leaf_num,
                               BTreeKey key, BTreeValue value) {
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
        /* Key already exists - update the value */
        CellPointer cell_ptr = ((CellPointer*)(page.raw + LEAF_NODE_HEADER_SIZE))[insert_index];
        LeafCell* cell = (LeafCell*)(page.raw + cell_ptr);
        cell->value = value;

        /* Write updated page back */
        s = pager_write_page(btree->pager, leaf_num, &page);
        return s;
    }

    /* Check if node is full */
    if (cell_count >= LEAF_NODE_MAX_CELLS) {
        /* TODO P1.15: Handle leaf split with parent update */
        return STATUS_FULL;
    }

    /* Node has space - insert normally */
    u16 cell_offset = page.generic.header.cell_content_offset - LEAF_CELL_SIZE;
    LeafCell* new_cell = (LeafCell*)(page.raw + cell_offset);
    new_cell->key = key;
    new_cell->value = value;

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
    if (child_page.generic.header.page_type == PAGE_TYPE_TABLE_LEAF) {
        *leaf_num_out = child_page_num;
        return STATUS_SUCCESS;
    }

    /* Otherwise, recursively find leaf */
    return find_leaf_for_key(btree, &child_page, key, leaf_num_out);
}

/*
 * Insert a key-value pair into the B-tree
 *
 * P1.14: Now handles node splits (root leaf splitting).
 *
 * @param btree  B-tree instance
 * @param key    Key to insert
 * @param value  Value to associate with key
 * @return       STATUS_SUCCESS or error code
 */
Status btree_insert(BTree* btree, BTreeKey key, BTreeValue value) {
    /* Validate parameters */
    if (!btree) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Read root page */
    Page page;
    Status s = pager_read_page(btree->pager, btree->root_page_num, &page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* Handle based on root type */
    if (page.generic.header.page_type == PAGE_TYPE_TABLE_LEAF) {
        /* Root is a leaf */
        u16 cell_count = page.generic.header.cell_count;

        /* Find insertion position */
        bool key_exists = false;
        u16 insert_index = leaf_node_find_insert_position(&page, key, &key_exists);

        if (key_exists) {
            /* Key already exists - update the value */
            CellPointer cell_ptr = ((CellPointer*)(page.raw + LEAF_NODE_HEADER_SIZE))[insert_index];
            LeafCell* cell = (LeafCell*)(page.raw + cell_ptr);
            cell->value = value;

            /* Write updated page back */
            s = pager_write_page(btree->pager, btree->root_page_num, &page);
            return s;
        }

        /* Check if node is full - trigger split */
        if (cell_count >= LEAF_NODE_MAX_CELLS) {
            /* Split the root leaf */
            return split_root_leaf(btree, &page, btree->root_page_num, key, value);
        }

        /* Insert into non-full root leaf */
        return insert_into_leaf(btree, btree->root_page_num, key, value);

    } else if (page.generic.header.page_type == PAGE_TYPE_TABLE_INTERNAL) {
        /* Root is internal - find the correct leaf */
        page_num_t leaf_num;
        s = find_leaf_for_key(btree, &page, key, &leaf_num);
        if (s != STATUS_SUCCESS) {
            return s;
        }

        /* Insert into the leaf */
        return insert_into_leaf(btree, leaf_num, key, value);

    } else {
        /* Invalid page type */
        return STATUS_CORRUPTION;
    }
}
