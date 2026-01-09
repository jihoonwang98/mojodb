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
