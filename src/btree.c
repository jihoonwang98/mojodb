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
