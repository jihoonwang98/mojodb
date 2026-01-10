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
    TEST_ASSERT_TRUE(LEAF_NODE_HEADER_SIZE == 18);  /* Updated in P1.16 (added next_leaf) */
    TEST_ASSERT_TRUE(INTERNAL_NODE_HEADER_TOTAL == 18);
}

void test_assert_equal_macros(void) {
    /* TEST_ASSERT_EQUAL_INT 테스트 */
    TEST_ASSERT_EQUAL_INT(4096, PAGE_SIZE);
    TEST_ASSERT_EQUAL_INT(18, LEAF_NODE_HEADER_SIZE);  /* Updated in P1.16 (added next_leaf) */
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

/* ============================================================
 * P1.6 Tests: Page Read/Write Operations
 * ============================================================ */

void test_pager_write_and_read_page(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* 새 페이지 작성 */
    Page write_page = {0};
    write_page.generic.header.page_type = PAGE_TYPE_TABLE_LEAF;
    write_page.generic.header.cell_count = 42;

    /* 페이지 1에 쓰기 */
    Status s = pager_write_page(pager, 1, &write_page);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    /* 페이지 1 읽기 */
    Page read_page;
    s = pager_read_page(pager, 1, &read_page);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    /* 검증 */
    TEST_ASSERT_EQUAL_INT(PAGE_TYPE_TABLE_LEAF, read_page.generic.header.page_type);
    TEST_ASSERT_EQUAL_INT(42, read_page.generic.header.cell_count);

    pager_close(pager);
}

void test_pager_read_metadata_page(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* Page 0 (metadata) 읽기 */
    Page page;
    Status s = pager_read_page(pager, 0, &page);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_EQUAL_INT(PAGE_TYPE_METADATA, page.metadata.header.page_type);
    TEST_ASSERT_EQUAL_HEX32(MOJODB_MAGIC, page.metadata.magic);
    TEST_ASSERT_EQUAL_INT(MOJODB_VERSION, page.metadata.version);
    TEST_ASSERT_EQUAL_INT(PAGE_SIZE, page.metadata.page_size);

    pager_close(pager);
}

void test_pager_write_multiple_pages(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* 여러 페이지 쓰기 */
    for (page_num_t i = 1; i <= 5; i++) {
        Page page = {0};
        page.generic.header.page_type = PAGE_TYPE_TABLE_LEAF;
        page.generic.header.cell_count = i * 10;

        Status s = pager_write_page(pager, i, &page);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    }

    /* 읽기 및 검증 */
    for (page_num_t i = 1; i <= 5; i++) {
        Page page;
        Status s = pager_read_page(pager, i, &page);
        TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL_INT(i * 10, page.generic.header.cell_count);
    }

    pager_close(pager);
}

void test_pager_read_write_persistence(void) {
    /* 쓰기 */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    Page write_page = {0};
    write_page.generic.header.page_type = PAGE_TYPE_TABLE_INTERNAL;
    write_page.generic.header.flags = PAGE_FLAG_DIRTY;
    pager_write_page(pager1, 1, &write_page);
    pager_close(pager1);

    /* 재오픈 후 읽기 */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    Page read_page;
    Status s = pager_read_page(pager2, 1, &read_page);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_EQUAL_INT(PAGE_TYPE_TABLE_INTERNAL, read_page.generic.header.page_type);
    TEST_ASSERT_EQUAL_INT(PAGE_FLAG_DIRTY, read_page.generic.header.flags);

    pager_close(pager2);
}

/* Error cases */
void test_pager_read_page_null_pager(void) {
    Page page;
    Status s = pager_read_page(NULL, 0, &page);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_pager_read_page_null_output(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    Status s = pager_read_page(pager, 0, NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);

    pager_close(pager);
}

void test_pager_write_page_null_pager(void) {
    Page page = {0};
    Status s = pager_write_page(NULL, 0, &page);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_pager_write_page_null_page(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    Status s = pager_write_page(pager, 0, NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);

    pager_close(pager);
}

void test_pager_read_beyond_file(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* 파일에 존재하지 않는 페이지 읽기 시도 */
    Page page;
    Status s = pager_read_page(pager, 100, &page);

    /* EOF를 만나면 IO_ERROR 반환 */
    TEST_ASSERT_EQUAL_INT(STATUS_IO_ERROR, s);

    pager_close(pager);
}

/* ============================================================
 * P1.7 Tests: Free Page Management
 * ============================================================ */

void test_pager_allocate_page_sequential(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* 초기 page_count = 1 (metadata only) */
    TEST_ASSERT_EQUAL_INT(1, pager_get_page_count(pager));

    /* 페이지 할당 - 순차적으로 증가 */
    page_num_t page1, page2, page3;
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, pager_allocate_page(pager, &page1));
    TEST_ASSERT_EQUAL_INT(1, page1);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, pager_allocate_page(pager, &page2));
    TEST_ASSERT_EQUAL_INT(2, page2);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, pager_allocate_page(pager, &page3));
    TEST_ASSERT_EQUAL_INT(3, page3);

    /* page_count 확인 */
    TEST_ASSERT_EQUAL_INT(4, pager_get_page_count(pager));

    pager_close(pager);
}

void test_pager_free_page_adds_to_freelist(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* 페이지 할당 */
    page_num_t page1, page2;
    pager_allocate_page(pager, &page1);
    pager_allocate_page(pager, &page2);

    /* page1을 free */
    Status s = pager_free_page(pager, page1);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    /* freelist_count 확인 */
    TEST_ASSERT_EQUAL_INT(1, pager->freelist_count);

    pager_close(pager);
}

void test_pager_allocate_page_reuses_freed(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* 3개 페이지 할당 */
    page_num_t page1, page2, page3;
    pager_allocate_page(pager, &page1);  /* 1 */
    pager_allocate_page(pager, &page2);  /* 2 */
    pager_allocate_page(pager, &page3);  /* 3 */

    /* page2를 free */
    pager_free_page(pager, page2);

    /* 다시 할당하면 page2를 재사용해야 함 */
    page_num_t page4;
    pager_allocate_page(pager, &page4);
    TEST_ASSERT_EQUAL_INT(page2, page4);  /* 2가 재사용됨 */

    /* freelist_count는 0이어야 함 */
    TEST_ASSERT_EQUAL_INT(0, pager->freelist_count);

    pager_close(pager);
}

void test_pager_freelist_persistence(void) {
    /* 페이지 할당 및 free */
    Pager* pager1 = NULL;
    pager_open(TEST_DB_FILE, &pager1);

    page_num_t page1, page2, page3;
    pager_allocate_page(pager1, &page1);
    pager_allocate_page(pager1, &page2);
    pager_allocate_page(pager1, &page3);

    /* page2를 free */
    pager_free_page(pager1, page2);
    pager_close(pager1);

    /* 재오픈 */
    Pager* pager2 = NULL;
    pager_open(TEST_DB_FILE, &pager2);

    /* freelist가 유지되어야 함 */
    TEST_ASSERT_EQUAL_INT(1, pager2->freelist_count);

    /* 할당 시 freed page를 재사용 */
    page_num_t page4;
    pager_allocate_page(pager2, &page4);
    TEST_ASSERT_EQUAL_INT(page2, page4);

    pager_close(pager2);
}

void test_pager_get_page_count(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* 초기 */
    TEST_ASSERT_EQUAL_INT(1, pager_get_page_count(pager));

    /* 페이지 할당 */
    page_num_t page;
    pager_allocate_page(pager, &page);
    TEST_ASSERT_EQUAL_INT(2, pager_get_page_count(pager));

    pager_close(pager);
}

void test_pager_multiple_free_and_allocate(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* 5개 페이지 할당 */
    page_num_t pages[5];
    for (int i = 0; i < 5; i++) {
        pager_allocate_page(pager, &pages[i]);
    }

    /* 3개 free (페이지 2, 3, 4) */
    pager_free_page(pager, pages[1]);
    pager_free_page(pager, pages[2]);
    pager_free_page(pager, pages[3]);

    TEST_ASSERT_EQUAL_INT(3, pager->freelist_count);

    /* 3개 다시 할당 - 역순으로 재사용됨 (LIFO) */
    page_num_t new_page;
    pager_allocate_page(pager, &new_page);
    TEST_ASSERT_EQUAL_INT(pages[3], new_page);  /* 마지막에 freed된 것부터 */

    pager_allocate_page(pager, &new_page);
    TEST_ASSERT_EQUAL_INT(pages[2], new_page);

    pager_allocate_page(pager, &new_page);
    TEST_ASSERT_EQUAL_INT(pages[1], new_page);

    TEST_ASSERT_EQUAL_INT(0, pager->freelist_count);

    pager_close(pager);
}

/* Error cases */
void test_pager_allocate_page_null_pager(void) {
    page_num_t page;
    Status s = pager_allocate_page(NULL, &page);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_pager_allocate_page_null_output(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    Status s = pager_allocate_page(pager, NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);

    pager_close(pager);
}

void test_pager_free_page_null_pager(void) {
    Status s = pager_free_page(NULL, 1);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_pager_free_page_metadata(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* Page 0 (metadata)를 free하면 안 됨 */
    Status s = pager_free_page(pager, 0);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);

    pager_close(pager);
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

    /* P1.6: Page read/write tests */
    RUN_TEST(test_pager_write_and_read_page);
    RUN_TEST(test_pager_read_metadata_page);
    RUN_TEST(test_pager_write_multiple_pages);
    RUN_TEST(test_pager_read_write_persistence);
    RUN_TEST(test_pager_read_page_null_pager);
    RUN_TEST(test_pager_read_page_null_output);
    RUN_TEST(test_pager_write_page_null_pager);
    RUN_TEST(test_pager_write_page_null_page);
    RUN_TEST(test_pager_read_beyond_file);

    /* P1.7: Free page management tests */
    RUN_TEST(test_pager_allocate_page_sequential);
    RUN_TEST(test_pager_free_page_adds_to_freelist);
    RUN_TEST(test_pager_allocate_page_reuses_freed);
    RUN_TEST(test_pager_freelist_persistence);
    RUN_TEST(test_pager_get_page_count);
    RUN_TEST(test_pager_multiple_free_and_allocate);
    RUN_TEST(test_pager_allocate_page_null_pager);
    RUN_TEST(test_pager_allocate_page_null_output);
    RUN_TEST(test_pager_free_page_null_pager);
    RUN_TEST(test_pager_free_page_metadata);

    return UNITY_END();
}
