#include "test_helper.h"
#include "pager.h"

/* P1.5 구현 전 스텁 테스트 */
void test_pager_structures_defined(void) {
    /* 구조체 크기 검증 */
    TEST_ASSERT_TRUE(sizeof(PageHeader) == 8);
    TEST_ASSERT_TRUE(sizeof(BTreeNodeHeader) == 6);
    TEST_ASSERT_TRUE(sizeof(InternalNodeHeader) == 4);
    TEST_ASSERT_TRUE(sizeof(MetadataPage) == PAGE_SIZE);
    TEST_ASSERT_TRUE(sizeof(Page) == PAGE_SIZE);
}

void test_page_constants(void) {
    TEST_ASSERT_TRUE(PAGE_SIZE == 4096);
    TEST_ASSERT_TRUE(LEAF_NODE_HEADER_SIZE == 14);
    TEST_ASSERT_TRUE(INTERNAL_NODE_HEADER_TOTAL == 18);
}

void test_assert_equal_macros(void) {
    /* TEST_ASSERT_EQUAL_INT 테스트 */
    TEST_ASSERT_EQUAL_INT(4096, PAGE_SIZE);
    TEST_ASSERT_EQUAL_INT(14, LEAF_NODE_HEADER_SIZE);
    TEST_ASSERT_EQUAL_INT(18, INTERNAL_NODE_HEADER_TOTAL);

    /* TEST_ASSERT_EQUAL_UINT 테스트 */
    TEST_ASSERT_EQUAL_UINT(8, sizeof(PageHeader));
    TEST_ASSERT_EQUAL_UINT(6, sizeof(BTreeNodeHeader));
    TEST_ASSERT_EQUAL_UINT(4, sizeof(InternalNodeHeader));
}

/* ============================================================
 * P1.5 Tests: Pager Initialization
 * ============================================================ */

void test_pager_open_new_file(void) {
    Pager* pager = NULL;
    Status s = pager_open(TEST_DB_FILE, &pager);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_NOT_NULL(pager);
    TEST_ASSERT_EQUAL_INT(1, pager->page_count);  /* metadata page만 존재 */

    pager_close(pager);
}

void test_pager_open_existing_file(void) {
    /* 파일 생성 */
    Pager* pager1 = NULL;
    Status s = pager_open(TEST_DB_FILE, &pager1);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    pager_close(pager1);

    /* 기존 파일 재오픈 */
    Pager* pager2 = NULL;
    s = pager_open(TEST_DB_FILE, &pager2);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_NOT_NULL(pager2);
    TEST_ASSERT_EQUAL_INT(1, pager2->page_count);

    pager_close(pager2);
}

void test_pager_close_succeeds(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    Status s = pager_close(pager);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
}

/* Error cases */
void test_pager_open_null_filename(void) {
    Pager* pager = NULL;
    Status s = pager_open(NULL, &pager);

    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
    TEST_ASSERT_NULL(pager);
}

void test_pager_open_null_output_pointer(void) {
    Status s = pager_open(TEST_DB_FILE, NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_pager_close_null_pager(void) {
    Status s = pager_close(NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_pager_close_persists_metadata(void) {
    /* 파일 생성 */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);
    pager_close(pager1);

    /* 재오픈하여 metadata 확인 */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    TEST_ASSERT_EQUAL_INT(1, pager2->page_count);

    pager_close(pager2);
}

int main(void) {
    UNITY_BEGIN();

    /* P1.4: Structure tests */
    RUN_TEST(test_pager_structures_defined);
    RUN_TEST(test_page_constants);
    RUN_TEST(test_assert_equal_macros);

    /* P1.5: Pager initialization tests */
    RUN_TEST(test_pager_open_new_file);
    RUN_TEST(test_pager_open_existing_file);
    RUN_TEST(test_pager_close_succeeds);
    RUN_TEST(test_pager_open_null_filename);
    RUN_TEST(test_pager_open_null_output_pointer);
    RUN_TEST(test_pager_close_null_pager);
    RUN_TEST(test_pager_close_persists_metadata);

    return UNITY_END();
}
