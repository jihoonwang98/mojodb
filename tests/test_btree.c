#include "test_helper.h"
#include "btree.h"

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

    return UNITY_END();
}
