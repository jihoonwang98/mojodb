#include "test_helper.h"
#include "buffer_pool.h"

/* ============================================================
 * P1.8 Tests: Buffer Pool
 * ============================================================ */

void test_buffer_pool_init_and_destroy(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BufferPool* pool = NULL;
    Status s = buffer_pool_init(pager, 10, &pool);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_NOT_NULL(pool);
    TEST_ASSERT_EQUAL_INT(10, pool->size);
    TEST_ASSERT_EQUAL_INT(0, pool->count);

    s = buffer_pool_destroy(pool);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    pager_close(pager);
}

void test_buffer_pool_get_page_cache_miss(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* Write a page to disk */
    Page write_page = {0};
    write_page.generic.header.page_type = PAGE_TYPE_TABLE_LEAF;
    write_page.generic.header.cell_count = 42;
    _pager_write_page_internal(pager, 1, &write_page);

    /* Create buffer pool */
    BufferPool* pool = NULL;
    buffer_pool_init(pager, 10, &pool);

    /* Get page (cache miss - should load from disk) */
    Page* page = NULL;
    Status s = buffer_pool_get_page(pool, 1, &page);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_NOT_NULL(page);
    TEST_ASSERT_EQUAL_INT(PAGE_TYPE_TABLE_LEAF, page->generic.header.page_type);
    TEST_ASSERT_EQUAL_INT(42, page->generic.header.cell_count);
    TEST_ASSERT_EQUAL_INT(1, pool->count);

    buffer_pool_destroy(pool);
    pager_close(pager);
}

void test_buffer_pool_get_page_cache_hit(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    Page write_page = {0};
    write_page.generic.header.cell_count = 99;
    _pager_write_page_internal(pager, 1, &write_page);

    BufferPool* pool = NULL;
    buffer_pool_init(pager, 10, &pool);

    /* First get - cache miss */
    Page* page1 = NULL;
    buffer_pool_get_page(pool, 1, &page1);
    TEST_ASSERT_EQUAL_INT(1, pool->count);

    /* Second get - cache hit (same page pointer) */
    Page* page2 = NULL;
    Status s = buffer_pool_get_page(pool, 1, &page2);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_EQUAL_PTR(page1, page2);  /* Same pointer = cache hit */
    TEST_ASSERT_EQUAL_INT(1, pool->count); /* Count unchanged */

    buffer_pool_destroy(pool);
    pager_close(pager);
}

void test_buffer_pool_lru_eviction(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* Write 3 pages to disk */
    for (page_num_t i = 1; i <= 3; i++) {
        Page page = {0};
        page.generic.header.cell_count = i * 10;
        _pager_write_page_internal(pager, i, &page);
    }

    /* Create small buffer pool (size = 2) */
    BufferPool* pool = NULL;
    buffer_pool_init(pager, 2, &pool);

    /* Load page 1 and 2 - fills buffer */
    Page* p1 = NULL;
    Page* p2 = NULL;
    buffer_pool_get_page(pool, 1, &p1);
    buffer_pool_get_page(pool, 2, &p2);
    TEST_ASSERT_EQUAL_INT(2, pool->count);

    /* Load page 3 - should evict page 1 (LRU) */
    Page* p3 = NULL;
    Status s = buffer_pool_get_page(pool, 3, &p3);

    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);
    TEST_ASSERT_NOT_NULL(p3);
    TEST_ASSERT_EQUAL_INT(30, p3->generic.header.cell_count);
    TEST_ASSERT_EQUAL_INT(2, pool->count); /* Still 2 (evicted one) */

    buffer_pool_destroy(pool);
    pager_close(pager);
}

void test_buffer_pool_mark_dirty(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    Page write_page = {0};
    _pager_write_page_internal(pager, 1, &write_page);

    BufferPool* pool = NULL;
    buffer_pool_init(pager, 10, &pool);

    /* Get page */
    Page* page = NULL;
    buffer_pool_get_page(pool, 1, &page);

    /* Modify page */
    page->generic.header.cell_count = 777;

    /* Mark as dirty */
    Status s = buffer_pool_mark_dirty(pool, 1);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    buffer_pool_destroy(pool);
    pager_close(pager);
}

void test_buffer_pool_flush_writes_dirty_pages(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    Page write_page = {0};
    _pager_write_page_internal(pager, 1, &write_page);

    BufferPool* pool = NULL;
    buffer_pool_init(pager, 10, &pool);

    /* Get page and modify */
    Page* page = NULL;
    buffer_pool_get_page(pool, 1, &page);
    page->generic.header.cell_count = 888;
    buffer_pool_mark_dirty(pool, 1);

    /* Flush */
    Status s = buffer_pool_flush(pool);
    TEST_ASSERT_EQUAL_INT(STATUS_SUCCESS, s);

    buffer_pool_destroy(pool);

    /* Verify persistence */
    Page read_page;
    pager_read_page(pager, 1, &read_page);
    TEST_ASSERT_EQUAL_INT(888, read_page.generic.header.cell_count);

    pager_close(pager);
}

void test_buffer_pool_dirty_page_written_on_eviction(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* Write 3 pages */
    for (page_num_t i = 1; i <= 3; i++) {
        Page page = {0};
        _pager_write_page_internal(pager, i, &page);
    }

    /* Small buffer pool (size = 2) */
    BufferPool* pool = NULL;
    buffer_pool_init(pager, 2, &pool);

    /* Load page 1, modify, mark dirty */
    Page* p1 = NULL;
    buffer_pool_get_page(pool, 1, &p1);
    p1->generic.header.cell_count = 555;
    buffer_pool_mark_dirty(pool, 1);

    /* Load page 2 */
    Page* p2 = NULL;
    buffer_pool_get_page(pool, 2, &p2);

    /* Load page 3 - evicts page 1 (dirty, should write) */
    Page* p3 = NULL;
    buffer_pool_get_page(pool, 3, &p3);

    buffer_pool_destroy(pool);

    /* Verify page 1 was written */
    Page read_page;
    pager_read_page(pager, 1, &read_page);
    TEST_ASSERT_EQUAL_INT(555, read_page.generic.header.cell_count);

    pager_close(pager);
}

void test_buffer_pool_pin_prevents_eviction(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    /* Write 3 pages */
    for (page_num_t i = 1; i <= 3; i++) {
        Page page = {0};
        page.generic.header.cell_count = i * 100;
        _pager_write_page_internal(pager, i, &page);
    }

    /* Buffer pool (size = 2) */
    BufferPool* pool = NULL;
    buffer_pool_init(pager, 2, &pool);

    /* Load page 1 and pin it */
    Page* p1 = NULL;
    buffer_pool_get_page(pool, 1, &p1);
    buffer_pool_pin_page(pool, 1);

    /* Load page 2 */
    Page* p2 = NULL;
    buffer_pool_get_page(pool, 2, &p2);

    /* Load page 3 - should evict page 2 (not pinned page 1) */
    Page* p3 = NULL;
    buffer_pool_get_page(pool, 3, &p3);

    /* Page 1 should still be in cache */
    Page* p1_again = NULL;
    buffer_pool_get_page(pool, 1, &p1_again);
    TEST_ASSERT_EQUAL_PTR(p1, p1_again);  /* Same pointer = still cached */

    buffer_pool_unpin_page(pool, 1);
    buffer_pool_destroy(pool);
    pager_close(pager);
}

/* Error cases */
void test_buffer_pool_init_null_pager(void) {
    BufferPool* pool = NULL;
    Status s = buffer_pool_init(NULL, 10, &pool);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_buffer_pool_init_null_output(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    Status s = buffer_pool_init(pager, 10, NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);

    pager_close(pager);
}

void test_buffer_pool_get_page_null_pool(void) {
    Page* page = NULL;
    Status s = buffer_pool_get_page(NULL, 1, &page);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);
}

void test_buffer_pool_get_page_null_output(void) {
    Pager* pager = NULL;
    pager_open(TEST_DB_FILE, &pager);

    BufferPool* pool = NULL;
    buffer_pool_init(pager, 10, &pool);

    Status s = buffer_pool_get_page(pool, 1, NULL);
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARGUMENT, s);

    buffer_pool_destroy(pool);
    pager_close(pager);
}

int main(void) {
    UNITY_BEGIN();

    /* P1.8: Buffer pool tests */
    RUN_TEST(test_buffer_pool_init_and_destroy);
    RUN_TEST(test_buffer_pool_get_page_cache_miss);
    RUN_TEST(test_buffer_pool_get_page_cache_hit);
    RUN_TEST(test_buffer_pool_lru_eviction);
    RUN_TEST(test_buffer_pool_mark_dirty);
    RUN_TEST(test_buffer_pool_flush_writes_dirty_pages);
    RUN_TEST(test_buffer_pool_dirty_page_written_on_eviction);
    RUN_TEST(test_buffer_pool_pin_prevents_eviction);
    RUN_TEST(test_buffer_pool_init_null_pager);
    RUN_TEST(test_buffer_pool_init_null_output);
    RUN_TEST(test_buffer_pool_get_page_null_pool);
    RUN_TEST(test_buffer_pool_get_page_null_output);

    return UNITY_END();
}
