#include "test_helper.h"
#include "btree.h"

/* ============================================================
 * Helper Functions for Variable-Length Payload API
 * ============================================================ */

/**
 * int64_t 값으로부터 payload 생성 (테스트용)
 * static buffer 반환 - free 불필요
 */
static inline const u8* create_int64_payload(int64_t value, u32* size_out) {
    static int64_t value_buffer;
    value_buffer = value;
    *size_out = sizeof(int64_t);
    return (const u8*)&value_buffer;
}

/**
 * payload에서 int64_t 값 추출
 */
static inline int64_t extract_int64_from_payload(const u8* payload, u32 payload_size) {
    TEST_ASSERT_EQUAL_UINT32(sizeof(int64_t), payload_size);
    return *(int64_t*)payload;
}

/**
 * int64 값을 btree에 삽입 (테스트 코드 가독성 향상)
 */
static inline Status test_insert_int64(BTree* btree, BTreeKey key, int64_t value) {
    u32 size;
    const u8* payload = create_int64_payload(value, &size);
    return btree_insert(btree, key, payload, size);
}

/**
 * btree 검색 후 int64 값 추출
 * 메모리 자동 해제 포함!
 */
static inline Status test_search_int64(BTree* btree, BTreeKey key, int64_t* value_out) {
    u8* payload = NULL;
    u32 payload_size = 0;
    Status s = btree_search(btree, key, &payload, &payload_size);

    if (s == STATUS_SUCCESS) {
        *value_out = extract_int64_from_payload(payload, payload_size);
        free(payload);  // 핵심: 메모리 해제!
    }

    return s;
}

/**
 * cursor에서 int64 값 가져오기
 * 메모리 자동 해제 포함!
 */
static inline Status test_cursor_get_int64(Cursor* cursor, int64_t* value_out) {
    u8* payload = NULL;
    u32 payload_size = 0;
    Status s = cursor_get_value(cursor, &payload, &payload_size);

    if (s == STATUS_SUCCESS) {
        *value_out = extract_int64_from_payload(payload, payload_size);
        free(payload);  // 핵심: 메모리 해제!
    }

    return s;
}

/* ============================================================
 * P1.20 Tests: Persistence - Integration Tests
 * ============================================================ */

void test_persistence_basic(void) {
    /* Session 1: Insert data */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    BTree* btree1 = NULL;
    btree_init(pager1, &btree1);

    /* Insert a few keys */
    test_insert_int64(btree1, 10, 100);
    test_insert_int64(btree1, 20, 200);
    test_insert_int64(btree1, 30, 300);

    btree_close(btree1);
    pager_close(pager1);

    /* Session 2: Reopen and verify */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    /* Read root page number from metadata */
    Page meta_page;
    pager_read_page(pager2, 0, &meta_page);
    page_num_t root_num = meta_page.metadata.first_table_root;

    BTree* btree2 = NULL;
    btree_open(pager2, root_num, &btree2);

    /* Verify all keys exist with correct values */
    int64_t value;
    Status s = test_search_int64(btree2, 10, &value);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_EQUAL_INT(100, value);

    s = test_search_int64(btree2, 20, &value);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_EQUAL_INT(200, value);

    s = test_search_int64(btree2, 30, &value);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_EQUAL_INT(300, value);

    btree_close(btree2);
    pager_close(pager2);
}

void test_persistence_multiple_keys(void) {
    /* Session 1: Insert 100 keys */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    BTree* btree1 = NULL;
    btree_init(pager1, &btree1);

    for (int i = 0; i < 100; i++) {
        test_insert_int64(btree1, i, i * 10);
    }

    btree_close(btree1);
    pager_close(pager1);

    /* Session 2: Verify all 100 keys */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    /* Read root from metadata */
    Page meta_page;
    pager_read_page(pager2, 0, &meta_page);
    page_num_t root_num = meta_page.metadata.first_table_root;

    BTree* btree2 = NULL;
    btree_open(pager2, root_num, &btree2);

    for (int i = 0; i < 100; i++) {
        int64_t value;
        Status s = test_search_int64(btree2, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT(i * 10, value);
    }

    btree_close(btree2);
    pager_close(pager2);
}

void test_persistence_after_split(void) {
    /* Session 1: Insert enough keys to trigger split */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    BTree* btree1 = NULL;
    btree_init(pager1, &btree1);

    /* Insert 300 keys (triggers split) */
    for (int i = 0; i < 300; i++) {
        Status s = test_insert_int64(btree1, i, i * 100);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    btree_close(btree1);
    pager_close(pager1);

    /* Session 2: Verify tree structure persisted */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    /* Read root from metadata */
    Page meta_page;
    pager_read_page(pager2, 0, &meta_page);
    page_num_t root_num = meta_page.metadata.first_table_root;

    BTree* btree2 = NULL;
    btree_open(pager2, root_num, &btree2);

    /* Verify all keys searchable */
    for (int i = 0; i < 300; i++) {
        int64_t value;
        Status s = test_search_int64(btree2, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT(i * 100, value);
    }

    /* Verify tree height > 1 (split occurred) */
    Page root;
    pager_read_page(btree2->pager, btree2->root_page_num, &root);
    TEST_ASSERT_EQUAL_INT(PAGE_TYPE_TABLE_INTERNAL, root.generic.header.page_type);

    btree_close(btree2);
    pager_close(pager2);
}

void test_persistence_large_dataset(void) {
    /* Session 1: Insert 1000 keys */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    BTree* btree1 = NULL;
    btree_init(pager1, &btree1);

    for (int i = 0; i < 1000; i++) {
        Status s = test_insert_int64(btree1, i, i * 1000);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    btree_close(btree1);
    pager_close(pager1);

    /* Session 2: Verify all 1000 keys */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    /* Read root from metadata */
    Page meta_page;
    pager_read_page(pager2, 0, &meta_page);
    page_num_t root_num = meta_page.metadata.first_table_root;

    BTree* btree2 = NULL;
    btree_open(pager2, root_num, &btree2);

    for (int i = 0; i < 1000; i++) {
        int64_t value;
        Status s = test_search_int64(btree2, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT(i * 1000, value);
    }

    btree_close(btree2);
    pager_close(pager2);
}

void test_persistence_cursor_traversal(void) {
    /* Session 1: Insert keys */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    BTree* btree1 = NULL;
    btree_init(pager1, &btree1);

    /* Insert 50 keys in random order */
    int keys[] = {25, 10, 40, 5, 30, 15, 45, 20, 35, 0,
                  48, 12, 33, 7, 42, 18, 27, 3, 38, 22,
                  46, 13, 31, 8, 43, 17, 28, 4, 37, 23,
                  47, 11, 32, 6, 41, 16, 29, 2, 36, 24,
                  49, 14, 34, 9, 44, 19, 26, 1, 39, 21};

    for (int i = 0; i < 50; i++) {
        test_insert_int64(btree1, keys[i], keys[i] * 10);
    }

    btree_close(btree1);
    pager_close(pager1);

    /* Session 2: Traverse with cursor */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    /* Read root from metadata */
    Page meta_page;
    pager_read_page(pager2, 0, &meta_page);
    page_num_t root_num = meta_page.metadata.first_table_root;

    BTree* btree2 = NULL;
    btree_open(pager2, root_num, &btree2);

    Cursor* cursor = NULL;
    Status s = cursor_create(btree2, &cursor);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    /* Verify sorted order */
    int expected_key = 0;
    while (!cursor_at_end(cursor)) {
        BTreeKey key;
        int64_t value;
        cursor_get_key(cursor, &key);
        test_cursor_get_int64(cursor, &value);

        TEST_ASSERT_EQUAL_INT(expected_key, key);
        TEST_ASSERT_EQUAL_INT(expected_key * 10, value);

        expected_key++;
        cursor_advance(cursor);
    }

    TEST_ASSERT_EQUAL_INT(50, expected_key);  /* All 50 keys traversed */

    cursor_close(cursor);
    btree_close(btree2);
    pager_close(pager2);
}

void test_persistence_multiple_reopens(void) {
    /* Session 1: Insert initial data */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    BTree* btree1 = NULL;
    btree_init(pager1, &btree1);

    for (int i = 0; i < 10; i++) {
        test_insert_int64(btree1, i, i);
    }

    btree_close(btree1);
    pager_close(pager1);

    /* Session 2: Add more data */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    /* Read root from metadata */
    Page meta_page;
    pager_read_page(pager2, 0, &meta_page);
    page_num_t root_num = meta_page.metadata.first_table_root;

    BTree* btree2 = NULL;
    btree_open(pager2, root_num, &btree2);

    for (int i = 10; i < 20; i++) {
        test_insert_int64(btree2, i, i);
    }

    btree_close(btree2);
    pager_close(pager2);

    /* Session 3: Add even more data */
    Pager* pager3 = NULL;
    pager_open(TEST_DB_FILE, &pager3);

    /* Read root from metadata */
    Page meta_page3;
    pager_read_page(pager3, 0, &meta_page3);
    page_num_t root_num3 = meta_page3.metadata.first_table_root;

    BTree* btree3 = NULL;
    btree_open(pager3, root_num3, &btree3);

    for (int i = 20; i < 30; i++) {
        test_insert_int64(btree3, i, i);
    }

    btree_close(btree3);
    pager_close(pager3);

    /* Session 4: Verify all data from all sessions */
    Pager* pager4 = NULL;
    pager_open(TEST_DB_FILE, &pager4);

    /* Read root from metadata */
    Page meta_page4;
    pager_read_page(pager4, 0, &meta_page4);
    page_num_t root_num4 = meta_page4.metadata.first_table_root;

    BTree* btree4 = NULL;
    btree_open(pager4, root_num4, &btree4);

    for (int i = 0; i < 30; i++) {
        int64_t value;
        Status s = test_search_int64(btree4, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT(i, value);
    }

    btree_close(btree4);
    pager_close(pager4);
}

void test_persistence_updates(void) {
    /* Session 1: Insert initial values */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    BTree* btree1 = NULL;
    btree_init(pager1, &btree1);

    for (int i = 0; i < 20; i++) {
        test_insert_int64(btree1, i, i * 10);
    }

    btree_close(btree1);
    pager_close(pager1);

    /* Session 2: Update values */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    /* Read root from metadata */
    Page meta_page;
    pager_read_page(pager2, 0, &meta_page);
    page_num_t root_num = meta_page.metadata.first_table_root;

    BTree* btree2 = NULL;
    btree_open(pager2, root_num, &btree2);

    for (int i = 0; i < 20; i++) {
        Status s = test_insert_int64(btree2, i, i * 100);  /* Try to update */
        TEST_ASSERT_EQUAL_INT(STATUS_DUPLICATE_KEY, s);  /* Updates rejected in Phase 2 */
    }

    btree_close(btree2);
    pager_close(pager2);

    /* Session 3: Verify updated values persisted */
    Pager* pager3 = NULL;
    pager_open(TEST_DB_FILE, &pager3);

    /* Read root from metadata */
    Page meta_page3;
    pager_read_page(pager3, 0, &meta_page3);
    page_num_t root_num3 = meta_page3.metadata.first_table_root;

    BTree* btree3 = NULL;
    btree_open(pager3, root_num3, &btree3);

    for (int i = 0; i < 20; i++) {
        int64_t value;
        Status s = test_search_int64(btree3, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT(i * 10, value);  /* Original value (updates were rejected) */
    }

    btree_close(btree3);
    pager_close(pager3);
}

void test_persistence_reverse_order(void) {
    /* Session 1: Insert in reverse order */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    BTree* btree1 = NULL;
    btree_init(pager1, &btree1);

    for (int i = 99; i >= 0; i--) {
        test_insert_int64(btree1, i, i * 5);
    }

    btree_close(btree1);
    pager_close(pager1);

    /* Session 2: Verify all keys in sorted order */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    /* Read root from metadata */
    Page meta_page;
    pager_read_page(pager2, 0, &meta_page);
    page_num_t root_num = meta_page.metadata.first_table_root;

    BTree* btree2 = NULL;
    btree_open(pager2, root_num, &btree2);

    Cursor* cursor = NULL;
    cursor_create(btree2, &cursor);

    int expected = 0;
    while (!cursor_at_end(cursor)) {
        BTreeKey key;
        int64_t value;
        cursor_get_key(cursor, &key);
        test_cursor_get_int64(cursor, &value);

        TEST_ASSERT_EQUAL_INT(expected, key);
        TEST_ASSERT_EQUAL_INT(expected * 5, value);

        expected++;
        cursor_advance(cursor);
    }

    TEST_ASSERT_EQUAL_INT(100, expected);

    cursor_close(cursor);
    btree_close(btree2);
    pager_close(pager2);
}

void test_persistence_with_buffer_flush(void) {
    /* Session 1: Insert data and explicitly flush buffer pool */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    BTree* btree1 = NULL;
    btree_init(pager1, &btree1);

    /* Insert 200 keys */
    for (int i = 0; i < 200; i++) {
        test_insert_int64(btree1, i, i * 7);
    }

    /* Buffer pool flush happens automatically on btree_close/pager_close */
    btree_close(btree1);
    pager_close(pager1);

    /* Session 2: Verify all data persisted */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    /* Read root from metadata */
    Page meta_page;
    pager_read_page(pager2, 0, &meta_page);
    page_num_t root_num = meta_page.metadata.first_table_root;

    BTree* btree2 = NULL;
    btree_open(pager2, root_num, &btree2);

    for (int i = 0; i < 200; i++) {
        int64_t value;
        Status s = test_search_int64(btree2, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT(i * 7, value);
    }

    btree_close(btree2);
    pager_close(pager2);
}

void test_persistence_empty_tree(void) {
    /* Session 1: Create empty tree */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    BTree* btree1 = NULL;
    btree_init(pager1, &btree1);

    /* Don't insert anything */

    btree_close(btree1);
    pager_close(pager1);

    /* Session 2: Verify tree is still empty */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    /* Read root from metadata */
    Page meta_page;
    pager_read_page(pager2, 0, &meta_page);
    page_num_t root_num = meta_page.metadata.first_table_root;

    BTree* btree2 = NULL;
    btree_open(pager2, root_num, &btree2);

    int64_t value;
    Status s = test_search_int64(btree2, 0, &value);
    TEST_ASSERT_EQUAL_INT(STATUS_NOT_FOUND, s);

    /* Cursor on empty tree */
    Cursor* cursor = NULL;
    cursor_create(btree2, &cursor);
    TEST_ASSERT_TRUE(cursor_at_end(cursor));

    cursor_close(cursor);
    btree_close(btree2);
    pager_close(pager2);
}

void test_persistence_file_size_check(void) {
    /* Session 1: Insert known amount of data */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    BTree* btree1 = NULL;
    btree_init(pager1, &btree1);

    /* Insert 500 keys */
    for (int i = 0; i < 500; i++) {
        test_insert_int64(btree1, i, i);
    }

    page_num_t page_count1 = pager_get_page_count(pager1);

    btree_close(btree1);
    pager_close(pager1);

    /* Session 2: Verify page count matches */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    page_num_t page_count2 = pager_get_page_count(pager2);
    TEST_ASSERT_EQUAL_INT(page_count1, page_count2);

    /* Read root from metadata */
    Page meta_page;
    pager_read_page(pager2, 0, &meta_page);
    page_num_t root_num = meta_page.metadata.first_table_root;

    BTree* btree2 = NULL;
    btree_open(pager2, root_num, &btree2);

    /* Verify all data */
    for (int i = 0; i < 500; i++) {
        int64_t value;
        Status s = test_search_int64(btree2, i, &value);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    btree_close(btree2);
    pager_close(pager2);
}

int main(void) {
    UNITY_BEGIN();

    /* P1.20: Persistence tests */
    RUN_TEST(test_persistence_basic);
    RUN_TEST(test_persistence_multiple_keys);
    RUN_TEST(test_persistence_after_split);
    RUN_TEST(test_persistence_large_dataset);
    RUN_TEST(test_persistence_cursor_traversal);
    RUN_TEST(test_persistence_multiple_reopens);
    RUN_TEST(test_persistence_updates);
    RUN_TEST(test_persistence_reverse_order);
    RUN_TEST(test_persistence_with_buffer_flush);
    RUN_TEST(test_persistence_empty_tree);
    RUN_TEST(test_persistence_file_size_check);

    return UNITY_END();
}
