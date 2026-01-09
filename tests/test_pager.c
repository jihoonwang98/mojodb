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

/* P1.5 구현 후 실제 테스트 예시 */
#if 0  /* P1.5 완료 시 활성화 */
void test_pager_open_new_file(void) {
    Pager* pager = NULL;
    Status s = pager_open(TEST_DB_FILE, &pager);

    TEST_ASSERT_EQUAL(STATUS_SUCCESS, s);
    TEST_ASSERT_NOT_NULL(pager);
    TEST_ASSERT_EQUAL(1, pager_get_page_count(pager));

    pager_close(pager);
}

void test_pager_open_existing_file(void) {
    Pager* pager1 = NULL;
    Status s = pager_open(TEST_DB_FILE, &pager1);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, s);
    pager_close(pager1);

    /* 기존 파일 재오픈 */
    Pager* pager2 = NULL;
    s = pager_open(TEST_DB_FILE, &pager2);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, s);
    TEST_ASSERT_NOT_NULL(pager2);

    pager_close(pager2);
}
#endif

int main(void) {
    UNITY_BEGIN();

    /* 현재 실행 가능한 테스트 */
    RUN_TEST(test_pager_structures_defined);
    RUN_TEST(test_page_constants);
    RUN_TEST(test_assert_equal_macros);

    /* P1.5 이후 활성화 */
    /* RUN_TEST(test_pager_open_new_file); */
    /* RUN_TEST(test_pager_open_existing_file); */

    return UNITY_END();
}
