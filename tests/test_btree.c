#include "test_helper.h"
#include "btree.h"

/* ============================================================
 * Helper Functions for Variable-Length Payload API
 * ============================================================ */

/**
 * create_int64_payload - Create payload from int64_t value (for testing)
 * @value: The int64_t value to convert
 * @size_out: Output parameter for payload size
 *
 * Returns: Pointer to static buffer containing the payload (no free needed)
 */
static inline const u8* create_int64_payload(int64_t value, u32* size_out) {
    static int64_t value_buffer;
    value_buffer = value;
    *size_out = sizeof(int64_t);
    return (const u8*)&value_buffer;
}

/**
 * extract_int64_from_payload - Extract int64_t value from payload
 * @payload: The payload buffer
 * @payload_size: Size of the payload
 *
 * Returns: The extracted int64_t value
 */
static inline int64_t extract_int64_from_payload(const u8* payload, u32 payload_size) {
    TEST_ASSERT_EQUAL_UINT32(sizeof(int64_t), payload_size);
    return *(int64_t*)payload;
}

/**
 * test_insert_int64 - Insert int64 value into btree (test helper)
 * @btree: The B-tree
 * @key: The key to insert
 * @value: The int64_t value to insert
 *
 * Returns: Status code
 */
static inline Status test_insert_int64(BTree* btree, BTreeKey key, int64_t value) {
    u32 size;
    const u8* payload = create_int64_payload(value, &size);
    return btree_insert(btree, key, payload, size);
}

/**
 * test_search_int64 - Search btree and extract int64 value
 * @btree: The B-tree
 * @key: The key to search
 * @value_out: Output parameter for the extracted int64_t value
 *
 * Returns: Status code
 *
 * Note: Automatically frees the payload memory returned by btree_search
 */
static inline Status test_search_int64(BTree* btree, BTreeKey key, int64_t* value_out) {
    u8* payload = NULL;
    u32 payload_size = 0;
    Status s = btree_search(btree, key, &payload, &payload_size);

    if (s == STATUS_SUCCESS) {
        *value_out = extract_int64_from_payload(payload, payload_size);
        free(payload);  /* Critical: free the allocated payload */
    }

    return s;
}

/**
 * test_cursor_get_int64 - Get int64 value from cursor
 * @cursor: The cursor
 * @value_out: Output parameter for the extracted int64_t value
 *
 * Returns: Status code
 *
 * Note: Automatically frees the payload memory returned by cursor_get_value
 */
static inline Status test_cursor_get_int64(Cursor* cursor, int64_t* value_out) {
    u8* payload = NULL;
    u32 payload_size = 0;
    Status s = cursor_get_value(cursor, &payload, &payload_size);

    if (s == STATUS_SUCCESS) {
        *value_out = extract_int64_from_payload(payload, payload_size);
        free(payload);  /* Critical: free the allocated payload */
    }

    return s;
}

/* ============================================================
 * P1.11 Tests: B-tree Initialization
 * ============================================================ */

void test_btree_init_creates_root(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    Status s = btree_init(pager, &btree);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_NOT_NULL(btree);
    TEST_ASSERT_NOT_NULL(btree->pager);
    TEST_ASSERT_EQUAL_PTR(pager, btree->pager);

    /* Root page should be allocated (page 1, since page 0 is metadata) */
    TEST_ASSERT_TRUE(btree->root_page_num > 0);

    btree_close(btree);
    pager_close(pager);
}

void test_btree_root_is_leaf(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Read root page */
    Page page;
    pager_read_page(pager, btree->root_page_num, &page);

    /* Root should be a leaf node */
    TEST_ASSERT_EQUAL_INT(PAGE_TYPE_TABLE_LEAF, page.generic.header.page_type);
    TEST_ASSERT_EQUAL_INT(1, page.table_leaf.btree_header.is_root);
    TEST_ASSERT_EQUAL_INT(0, page.generic.header.cell_count);
    TEST_ASSERT_EQUAL_INT(INVALID_PAGE_NUM, page.table_leaf.btree_header.parent);

    btree_close(btree);
    pager_close(pager);
}

void test_btree_open_existing(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* Create B-tree */
    BTree* btree1 = NULL;
    btree_init(pager, &btree1);
    page_num_t root = btree1->root_page_num;
    btree_close(btree1);

    /* Open existing B-tree */
    BTree* btree2 = NULL;
    Status s = btree_open(pager, root, &btree2);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_NOT_NULL(btree2);
    TEST_ASSERT_EQUAL_INT(root, btree2->root_page_num);

    btree_close(btree2);
    pager_close(pager);
}

void test_btree_close_success(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    Status s = btree_close(btree);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    pager_close(pager);
}

/* Error cases */
void test_btree_init_null_pager(void) {
    BTree* btree = NULL;
    Status s = btree_init(NULL, &btree);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_btree_init_null_output(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    Status s = btree_init(pager, NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);

    pager_close(pager);
}

void test_btree_open_null_pager(void) {
    BTree* btree = NULL;
    Status s = btree_open(NULL, 1, &btree);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_btree_open_null_output(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    Status s = btree_open(pager, 1, NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);

    pager_close(pager);
}

void test_btree_close_null_btree(void) {
    Status s = btree_close(NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

/* ============================================================
 * P1.12 Tests: B-tree Search Operation
 * ============================================================ */

/* Helper function to manually insert a cell into a leaf node */
void insert_cell_into_leaf(Page* page, BTreeKey key, const u8* payload, u32 payload_size) {
    u16 cell_count = page->generic.header.cell_count;

    /* Calculate cell size for variable-length payload */
    u16 cell_size = LEAF_CELL_SIZE(payload_size);

    /* Create the cell at the end of content area */
    u16 cell_offset = page->generic.header.cell_content_offset - cell_size;
    LeafCell* cell = (LeafCell*)(page->raw + cell_offset);
    cell->key = key;
    cell->payload_size = payload_size;
    memcpy(cell->payload, payload, payload_size);

    /* Add cell pointer at the end of cell pointer array */
    CellPointer* cell_ptr = (CellPointer*)(page->raw + LEAF_NODE_HEADER_SIZE + cell_count * CELL_POINTER_SIZE);
    *cell_ptr = cell_offset;

    /* Update header */
    page->generic.header.cell_count++;
    page->generic.header.cell_content_offset = cell_offset;
}

void test_btree_search_empty_tree(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Search in empty tree should return NOT_FOUND */
    int64_t value;
    Status s = test_search_int64(btree, 42, &value);
    TEST_ASSERT_EQUAL_INT(STATUS_NOT_FOUND, s);

    btree_close(btree);
    pager_close(pager);
}

void test_btree_search_single_key(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Manually insert a cell into root */
    Page page;
    pager_read_page(pager, btree->root_page_num, &page);
    u32 size;
    const u8* payload = create_int64_payload(100, &size);
    insert_cell_into_leaf(&page, 42, payload, size);
    pager_write_page(pager, btree->root_page_num, &page);

    /* Search for the key */
    int64_t value;
    Status s = test_search_int64(btree, 42, &value);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_EQUAL_INT64(100, value);

    btree_close(btree);
    pager_close(pager);
}

void test_btree_search_multiple_keys_sorted(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Manually insert multiple cells (keys must be sorted) */
    Page page;
    pager_read_page(pager, btree->root_page_num, &page);
    u32 size;
    const u8* payload;

    payload = create_int64_payload(100, &size);
    insert_cell_into_leaf(&page, 10, payload, size);
    payload = create_int64_payload(200, &size);
    insert_cell_into_leaf(&page, 20, payload, size);
    payload = create_int64_payload(300, &size);
    insert_cell_into_leaf(&page, 30, payload, size);
    payload = create_int64_payload(400, &size);
    insert_cell_into_leaf(&page, 40, payload, size);
    payload = create_int64_payload(500, &size);
    insert_cell_into_leaf(&page, 50, payload, size);
    pager_write_page(pager, btree->root_page_num, &page);

    /* Search for all keys */
    int64_t value;

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 10, &value));
    TEST_ASSERT_EQUAL_INT64(100, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 20, &value));
    TEST_ASSERT_EQUAL_INT64(200, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 30, &value));
    TEST_ASSERT_EQUAL_INT64(300, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 40, &value));
    TEST_ASSERT_EQUAL_INT64(400, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 50, &value));
    TEST_ASSERT_EQUAL_INT64(500, value);

    btree_close(btree);
    pager_close(pager);
}

void test_btree_search_not_found(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Manually insert multiple cells */
    Page page;
    pager_read_page(pager, btree->root_page_num, &page);
    u32 size;
    const u8* payload;
    payload = create_int64_payload(100, &size);
    insert_cell_into_leaf(&page, 10, payload, size);
    payload = create_int64_payload(200, &size);
    insert_cell_into_leaf(&page, 20, payload, size);
    payload = create_int64_payload(300, &size);
    insert_cell_into_leaf(&page, 30, payload, size);
    pager_write_page(pager, btree->root_page_num, &page);

    /* Search for non-existent keys */
    int64_t value;

    TEST_ASSERT_EQUAL_INT(STATUS_NOT_FOUND, test_search_int64(btree, 5, &value));
    TEST_ASSERT_EQUAL_INT(STATUS_NOT_FOUND, test_search_int64(btree, 15, &value));
    TEST_ASSERT_EQUAL_INT(STATUS_NOT_FOUND, test_search_int64(btree, 25, &value));
    TEST_ASSERT_EQUAL_INT(STATUS_NOT_FOUND, test_search_int64(btree, 35, &value));
    TEST_ASSERT_EQUAL_INT(STATUS_NOT_FOUND, test_search_int64(btree, 100, &value));

    btree_close(btree);
    pager_close(pager);
}

void test_btree_search_boundary_keys(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Test with extreme values */
    Page page;
    pager_read_page(pager, btree->root_page_num, &page);
    u32 size;
    const u8* payload;
    payload = create_int64_payload(1, &size);
    insert_cell_into_leaf(&page, -1000, payload, size);
    payload = create_int64_payload(2, &size);
    insert_cell_into_leaf(&page, 0, payload, size);
    payload = create_int64_payload(3, &size);
    insert_cell_into_leaf(&page, 1000, payload, size);
    pager_write_page(pager, btree->root_page_num, &page);

    int64_t value;

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, -1000, &value));
    TEST_ASSERT_EQUAL_INT64(1, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 0, &value));
    TEST_ASSERT_EQUAL_INT64(2, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 1000, &value));
    TEST_ASSERT_EQUAL_INT64(3, value);

    btree_close(btree);
    pager_close(pager);
}

/* Error cases */
void test_btree_search_null_btree(void) {
    u8* payload = NULL;
    u32 payload_size = 0;
    Status s = btree_search(NULL, 42, &payload, &payload_size);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_btree_search_null_value_out(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    Status s = btree_search(btree, 42, NULL, NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);

    btree_close(btree);
    pager_close(pager);
}

/* ============================================================
 * P1.13 Tests: B-tree Insertion (No Split)
 * ============================================================ */

void test_btree_insert_into_empty_tree(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert into empty tree */
    Status s = test_insert_int64(btree, 42, 100);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    /* Verify insertion by searching */
    int64_t value;
    s = test_search_int64(btree, 42, &value);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_EQUAL_INT64(100, value);

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_multiple_keys_sorted(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert keys in sorted order */
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 10, 100));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 20, 200));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 30, 300));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 40, 400));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 50, 500));

    /* Verify all keys */
    int64_t value;
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 10, &value));
    TEST_ASSERT_EQUAL_INT64(100, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 20, &value));
    TEST_ASSERT_EQUAL_INT64(200, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 30, &value));
    TEST_ASSERT_EQUAL_INT64(300, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 40, &value));
    TEST_ASSERT_EQUAL_INT64(400, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 50, &value));
    TEST_ASSERT_EQUAL_INT64(500, value);

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_unsorted_keys(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert keys in random order */
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 30, 300));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 10, 100));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 50, 500));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 20, 200));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 40, 400));

    /* Verify all keys are found (should be sorted internally) */
    int64_t value;
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 10, &value));
    TEST_ASSERT_EQUAL_INT64(100, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 20, &value));
    TEST_ASSERT_EQUAL_INT64(200, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 30, &value));
    TEST_ASSERT_EQUAL_INT64(300, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 40, &value));
    TEST_ASSERT_EQUAL_INT64(400, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 50, &value));
    TEST_ASSERT_EQUAL_INT64(500, value);

    /* Verify internal order by reading the page directly */
    Page page;
    pager_read_page(pager, btree->root_page_num, &page);
    TEST_ASSERT_EQUAL_INT(5, page.generic.header.cell_count);

    /* Check that keys are sorted in the cell pointer array */
    for (u16 i = 0; i < 4; i++) {
        CellPointer ptr1 = ((CellPointer*)(page.raw + LEAF_NODE_HEADER_SIZE))[i];
        CellPointer ptr2 = ((CellPointer*)(page.raw + LEAF_NODE_HEADER_SIZE))[i + 1];

        LeafCell* cell1 = (LeafCell*)(page.raw + ptr1);
        LeafCell* cell2 = (LeafCell*)(page.raw + ptr2);

        TEST_ASSERT_TRUE(cell1->key < cell2->key);  /* Keys must be sorted */
    }

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_duplicate_key_updates_value(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert a key */
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 42, 100));

    /* Insert same key with different value (Phase 2: duplicate keys rejected) */
    TEST_ASSERT_EQUAL_INT(STATUS_DUPLICATE_KEY, test_insert_int64(btree, 42, 999));

    /* Verify original value is unchanged */
    int64_t value;
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 42, &value));
    TEST_ASSERT_EQUAL_INT64(100, value);

    /* Verify only one key exists (no duplicate) */
    Page page;
    pager_read_page(pager, btree->root_page_num, &page);
    TEST_ASSERT_EQUAL_INT(1, page.generic.header.cell_count);

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_many_keys(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert 100 keys */
    for (int i = 0; i < 100; i++) {
        Status s = test_insert_int64(btree, i, i * 10);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Verify all keys */
    for (int i = 0; i < 100; i++) {
        int64_t value;
        Status s = test_search_int64(btree, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT64(i * 10, value);
    }

    /* Verify count */
    Page page;
    pager_read_page(pager, btree->root_page_num, &page);
    TEST_ASSERT_EQUAL_INT(100, page.generic.header.cell_count);

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_full_node_triggers_split(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Fill the node to maximum capacity (255 keys) */
    for (int i = 0; i < LEAF_NODE_MAX_CELLS; i++) {
        Status s = test_insert_int64(btree, i, i * 10);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Verify node is full */
    Page page;
    page_num_t old_root = btree->root_page_num;
    pager_read_page(pager, old_root, &page);
    TEST_ASSERT_EQUAL_INT(LEAF_NODE_MAX_CELLS, page.generic.header.cell_count);

    /* Insert one more - should trigger split (P1.14) */
    Status s = test_insert_int64(btree, 9999, 99990);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    /* After split, root should be internal node */
    pager_read_page(pager, btree->root_page_num, &page);
    TEST_ASSERT_EQUAL_INT(PAGE_TYPE_TABLE_INTERNAL, page.generic.header.page_type);

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_negative_keys(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert negative and positive keys */
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, -100, 1));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, -50, 2));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 0, 3));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 50, 4));
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_insert_int64(btree, 100, 5));

    /* Verify all keys */
    int64_t value;
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, -100, &value));
    TEST_ASSERT_EQUAL_INT64(1, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, -50, &value));
    TEST_ASSERT_EQUAL_INT64(2, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 0, &value));
    TEST_ASSERT_EQUAL_INT64(3, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 50, &value));
    TEST_ASSERT_EQUAL_INT64(4, value);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_search_int64(btree, 100, &value));
    TEST_ASSERT_EQUAL_INT64(5, value);

    btree_close(btree);
    pager_close(pager);
}

/* Error cases */
void test_btree_insert_null_btree(void) {
    u32 size;
    const u8* payload = create_int64_payload(100, &size);
    Status s = btree_insert(NULL, 42, payload, size);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

/* ============================================================
 * P1.14 Tests: B-tree Node Splitting
 * ============================================================ */

void test_btree_insert_triggers_leaf_split(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Fill root to maximum (255 keys) */
    for (int i = 0; i < LEAF_NODE_MAX_CELLS; i++) {
        Status s = test_insert_int64(btree, i, i * 10);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Insert one more - should trigger split (P1.14) */
    Status s = test_insert_int64(btree, LEAF_NODE_MAX_CELLS, LEAF_NODE_MAX_CELLS * 10);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    /* Verify all 256 keys are searchable */
    for (int i = 0; i <= LEAF_NODE_MAX_CELLS; i++) {
        int64_t value;
        s = test_search_int64(btree, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT64(i * 10, value);
    }

    btree_close(btree);
    pager_close(pager);
}

void test_btree_split_increases_tree_height(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Fill and trigger split */
    for (int i = 0; i <= LEAF_NODE_MAX_CELLS; i++) {
        test_insert_int64(btree, i, i * 10);
    }

    /* After split, root should be internal node */
    Page root_page;
    pager_read_page(pager, btree->root_page_num, &root_page);

    /* Root might be new page or might have changed type */
    bool is_internal = (root_page.generic.header.page_type == PAGE_TYPE_TABLE_INTERNAL);
    TEST_ASSERT_TRUE(is_internal);

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_up_to_512_keys(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* P1.14: Insert up to 512 keys (2 full leaves after one root split) */
    /* Beyond this requires non-root leaf splitting (P1.15) */
    for (int i = 0; i < 512; i++) {
        Status s = test_insert_int64(btree, i, i * 10);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Verify all keys are searchable */
    for (int i = 0; i < 512; i++) {
        int64_t value;
        Status s = test_search_int64(btree, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT64(i * 10, value);
    }

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_reverse_order_up_to_512(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert in reverse order - tests different split scenarios */
    /* P1.14: Limited to 512 keys max */
    for (int i = 511; i >= 0; i--) {
        Status s = test_insert_int64(btree, i, i * 10);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Verify all keys */
    for (int i = 0; i < 512; i++) {
        int64_t value;
        Status s = test_search_int64(btree, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT64(i * 10, value);
    }

    btree_close(btree);
    pager_close(pager);
}

void test_btree_split_with_duplicate_updates(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert 400 keys (within P1.14 limit of 512) */
    for (int i = 0; i < 400; i++) {
        Status s = test_insert_int64(btree, i, i * 10);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Try to update some keys after split (Phase 2: should be rejected) */
    for (int i = 0; i < 400; i += 10) {
        Status s = test_insert_int64(btree, i, i * 999);
        TEST_ASSERT_EQUAL_INT(STATUS_DUPLICATE_KEY, s);
    }

    /* Verify original values are unchanged */
    for (int i = 0; i < 400; i++) {
        int64_t value;
        Status s = test_search_int64(btree, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT64(i * 10, value);
    }

    btree_close(btree);
    pager_close(pager);
}

/* ============================================================
 * P1.15 Tests: Complete B-tree Insertion with Cascading Splits
 * ============================================================ */

void test_btree_insert_beyond_512_keys(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* P1.15: Insert beyond 512 keys - requires non-root leaf splitting */
    for (int i = 0; i < 1000; i++) {
        Status s = test_insert_int64(btree, i, i * 10);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Verify all keys are searchable */
    for (int i = 0; i < 1000; i++) {
        int64_t value;
        Status s = test_search_int64(btree, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT64(i * 10, value);
    }

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_large_dataset(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert 5000 keys to test multiple levels of splits */
    for (int i = 0; i < 5000; i++) {
        Status s = test_insert_int64(btree, i, i * 100);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Verify all keys */
    for (int i = 0; i < 5000; i++) {
        int64_t value;
        Status s = test_search_int64(btree, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT64(i * 100, value);
    }

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_reverse_large_dataset(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert 5000 keys in reverse order - stresses different split paths */
    for (int i = 4999; i >= 0; i--) {
        Status s = test_insert_int64(btree, i, i * 100);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Verify all keys */
    for (int i = 0; i < 5000; i++) {
        int64_t value;
        Status s = test_search_int64(btree, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT64(i * 100, value);
    }

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_random_pattern(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert keys with gaps - tests various split scenarios */
    for (int i = 0; i < 2000; i++) {
        /* Create pseudo-random pattern: i * 7 % 10000 */
        int key = (i * 7) % 10000;
        Status s = test_insert_int64(btree, key, key * 2);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Verify all inserted keys */
    for (int i = 0; i < 2000; i++) {
        int key = (i * 7) % 10000;
        int64_t value;
        Status s = test_search_int64(btree, key, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT64(key * 2, value);
    }

    btree_close(btree);
    pager_close(pager);
}

void test_btree_cascading_splits(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert enough keys to trigger cascading splits
     * With max 255 keys per leaf and 339 per internal node,
     * we need to insert many keys to fill multiple levels */
    for (int i = 0; i < 10000; i++) {
        Status s = test_insert_int64(btree, i, i * 5);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Verify all keys are still searchable */
    for (int i = 0; i < 10000; i++) {
        int64_t value;
        Status s = test_search_int64(btree, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT64(i * 5, value);
    }

    btree_close(btree);
    pager_close(pager);
}

void test_btree_insert_with_updates_large(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert 3000 keys */
    for (int i = 0; i < 3000; i++) {
        Status s = test_insert_int64(btree, i, i);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* Try to update every 5th key (Phase 2: should be rejected) */
    for (int i = 0; i < 3000; i += 5) {
        Status s = test_insert_int64(btree, i, i * 1000);
        TEST_ASSERT_EQUAL_INT(STATUS_DUPLICATE_KEY, s);
    }

    /* Verify all original values are unchanged */
    for (int i = 0; i < 3000; i++) {
        int64_t value;
        Status s = test_search_int64(btree, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT64(i, value);
    }

    btree_close(btree);
    pager_close(pager);
}

/* ============================================================
 * P1.16 Tests: B-tree Cursor
 * ============================================================ */

void test_cursor_on_empty_tree(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    Cursor* cursor = NULL;
    Status s = cursor_create(btree, &cursor);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_NOT_NULL(cursor);

    /* Empty tree - cursor should be at end */
    TEST_ASSERT_TRUE(cursor_at_end(cursor));

    cursor_close(cursor);
    btree_close(btree);
    pager_close(pager);
}

void test_cursor_single_key(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert one key */
    test_insert_int64(btree, 42, 100);

    /* Create cursor */
    Cursor* cursor = NULL;
    Status s = cursor_create(btree, &cursor);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    /* Should not be at end */
    TEST_ASSERT_FALSE(cursor_at_end(cursor));

    /* Get key and value */
    BTreeKey key;
    int64_t value;
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, cursor_get_key(cursor, &key));
    TEST_ASSERT_EQUAL_INT64(42, key);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, test_cursor_get_int64(cursor, &value));
    TEST_ASSERT_EQUAL_INT64(100, value);

    /* Advance - should reach end */
    s = cursor_advance(cursor);
    TEST_ASSERT_EQUAL_INT(STATUS_NOT_FOUND, s);
    TEST_ASSERT_TRUE(cursor_at_end(cursor));

    cursor_close(cursor);
    btree_close(btree);
    pager_close(pager);
}

void test_cursor_multiple_keys_in_order(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert keys: 10, 20, 30, 40, 50 */
    for (int i = 1; i <= 5; i++) {
        test_insert_int64(btree, i * 10, i * 100);
    }

    /* Create cursor and traverse */
    Cursor* cursor = NULL;
    cursor_create(btree, &cursor);

    BTreeKey key;
    int64_t value;

    /* Key 10 */
    TEST_ASSERT_FALSE(cursor_at_end(cursor));
    cursor_get_key(cursor, &key);
    test_cursor_get_int64(cursor, &value);
    TEST_ASSERT_EQUAL_INT64(10, key);
    TEST_ASSERT_EQUAL_INT64(100, value);

    /* Key 20 */
    cursor_advance(cursor);
    cursor_get_key(cursor, &key);
    test_cursor_get_int64(cursor, &value);
    TEST_ASSERT_EQUAL_INT64(20, key);
    TEST_ASSERT_EQUAL_INT64(200, value);

    /* Key 30 */
    cursor_advance(cursor);
    cursor_get_key(cursor, &key);
    test_cursor_get_int64(cursor, &value);
    TEST_ASSERT_EQUAL_INT64(30, key);
    TEST_ASSERT_EQUAL_INT64(300, value);

    /* Key 40 */
    cursor_advance(cursor);
    cursor_get_key(cursor, &key);
    test_cursor_get_int64(cursor, &value);
    TEST_ASSERT_EQUAL_INT64(40, key);
    TEST_ASSERT_EQUAL_INT64(400, value);

    /* Key 50 */
    cursor_advance(cursor);
    cursor_get_key(cursor, &key);
    test_cursor_get_int64(cursor, &value);
    TEST_ASSERT_EQUAL_INT64(50, key);
    TEST_ASSERT_EQUAL_INT64(500, value);

    /* End of tree */
    Status s = cursor_advance(cursor);
    TEST_ASSERT_EQUAL_INT(STATUS_NOT_FOUND, s);
    TEST_ASSERT_TRUE(cursor_at_end(cursor));

    cursor_close(cursor);
    btree_close(btree);
    pager_close(pager);
}

void test_cursor_traverse_all_keys(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert 100 keys */
    for (int i = 0; i < 100; i++) {
        test_insert_int64(btree, i, i * 10);
    }

    /* Traverse with cursor and verify all keys */
    Cursor* cursor = NULL;
    cursor_create(btree, &cursor);

    int count = 0;
    while (!cursor_at_end(cursor)) {
        BTreeKey key;
        int64_t value;
        cursor_get_key(cursor, &key);
        test_cursor_get_int64(cursor, &value);

        TEST_ASSERT_EQUAL_INT64(count, key);
        TEST_ASSERT_EQUAL_INT64(count * 10, value);

        count++;
        if (!cursor_at_end(cursor)) {
            cursor_advance(cursor);
        } else {
            break;
        }
    }

    TEST_ASSERT_EQUAL_INT(100, count);

    cursor_close(cursor);
    btree_close(btree);
    pager_close(pager);
}

void test_cursor_across_multiple_nodes(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert 500 keys to trigger multiple leaf splits */
    for (int i = 0; i < 500; i++) {
        test_insert_int64(btree, i, i * 2);
    }

    /* Traverse all keys with cursor */
    Cursor* cursor = NULL;
    cursor_create(btree, &cursor);

    int count = 0;
    BTreeKey prev_key = -1;
    while (!cursor_at_end(cursor)) {
        BTreeKey key;
        int64_t value;
        cursor_get_key(cursor, &key);
        test_cursor_get_int64(cursor, &value);

        /* Verify sorted order */
        TEST_ASSERT_TRUE(key > prev_key);
        TEST_ASSERT_EQUAL_INT64(count, key);
        TEST_ASSERT_EQUAL_INT64(count * 2, value);

        prev_key = key;
        count++;

        if (count < 500) {
            cursor_advance(cursor);
        } else {
            break;
        }
    }

    TEST_ASSERT_EQUAL_INT(500, count);

    cursor_close(cursor);
    btree_close(btree);
    pager_close(pager);
}

void test_cursor_with_unsorted_inserts(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    /* Insert keys in random order */
    int keys[] = {50, 20, 80, 10, 60, 30, 90, 40, 70};
    int n = sizeof(keys) / sizeof(keys[0]);

    for (int i = 0; i < n; i++) {
        test_insert_int64(btree, keys[i], keys[i] * 10);
    }

    /* Cursor should return keys in sorted order */
    Cursor* cursor = NULL;
    cursor_create(btree, &cursor);

    int expected[] = {10, 20, 30, 40, 50, 60, 70, 80, 90};
    int i = 0;
    while (!cursor_at_end(cursor)) {
        BTreeKey key;
        int64_t value;
        cursor_get_key(cursor, &key);
        test_cursor_get_int64(cursor, &value);

        TEST_ASSERT_EQUAL_INT64(expected[i], key);
        TEST_ASSERT_EQUAL_INT64(expected[i] * 10, value);

        i++;
        if (i < n) {
            cursor_advance(cursor);
        } else {
            break;
        }
    }

    TEST_ASSERT_EQUAL_INT(n, i);

    cursor_close(cursor);
    btree_close(btree);
    pager_close(pager);
}

/* Error cases */
void test_cursor_null_btree(void) {
    Cursor* cursor = NULL;
    Status s = cursor_create(NULL, &cursor);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_cursor_null_output(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BTree* btree = NULL;
    btree_init(pager, &btree);

    Status s = cursor_create(btree, NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);

    btree_close(btree);
    pager_close(pager);
}

int main(void) {
    UNITY_BEGIN();

    /* P1.11: B-tree initialization tests */
    RUN_TEST(test_btree_init_creates_root);
    RUN_TEST(test_btree_root_is_leaf);
    RUN_TEST(test_btree_open_existing);
    RUN_TEST(test_btree_close_success);
    RUN_TEST(test_btree_init_null_pager);
    RUN_TEST(test_btree_init_null_output);
    RUN_TEST(test_btree_open_null_pager);
    RUN_TEST(test_btree_open_null_output);
    RUN_TEST(test_btree_close_null_btree);

    /* P1.12: B-tree search tests */
    RUN_TEST(test_btree_search_empty_tree);
    RUN_TEST(test_btree_search_single_key);
    RUN_TEST(test_btree_search_multiple_keys_sorted);
    RUN_TEST(test_btree_search_not_found);
    RUN_TEST(test_btree_search_boundary_keys);
    RUN_TEST(test_btree_search_null_btree);
    RUN_TEST(test_btree_search_null_value_out);

    /* P1.13: B-tree insertion tests */
    RUN_TEST(test_btree_insert_into_empty_tree);
    RUN_TEST(test_btree_insert_multiple_keys_sorted);
    RUN_TEST(test_btree_insert_unsorted_keys);
    RUN_TEST(test_btree_insert_duplicate_key_updates_value);
    RUN_TEST(test_btree_insert_many_keys);
    RUN_TEST(test_btree_insert_full_node_triggers_split);
    RUN_TEST(test_btree_insert_negative_keys);
    RUN_TEST(test_btree_insert_null_btree);

    /* P1.14: B-tree node splitting tests */
    RUN_TEST(test_btree_insert_triggers_leaf_split);
    RUN_TEST(test_btree_split_increases_tree_height);
    RUN_TEST(test_btree_insert_up_to_512_keys);
    RUN_TEST(test_btree_insert_reverse_order_up_to_512);
    RUN_TEST(test_btree_split_with_duplicate_updates);

    /* P1.15: Complete B-tree insertion with cascading splits */
    RUN_TEST(test_btree_insert_beyond_512_keys);
    RUN_TEST(test_btree_insert_large_dataset);
    RUN_TEST(test_btree_insert_reverse_large_dataset);
    RUN_TEST(test_btree_insert_random_pattern);
    RUN_TEST(test_btree_cascading_splits);
    RUN_TEST(test_btree_insert_with_updates_large);

    /* P1.16: B-tree cursor tests */
    RUN_TEST(test_cursor_on_empty_tree);
    RUN_TEST(test_cursor_single_key);
    RUN_TEST(test_cursor_multiple_keys_in_order);
    RUN_TEST(test_cursor_traverse_all_keys);
    RUN_TEST(test_cursor_across_multiple_nodes);
    RUN_TEST(test_cursor_with_unsorted_inserts);
    RUN_TEST(test_cursor_null_btree);
    RUN_TEST(test_cursor_null_output);

    return UNITY_END();
}
