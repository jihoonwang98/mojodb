#ifndef MOJODB_BUFFER_POOL_H
#define MOJODB_BUFFER_POOL_H

#include "common.h"
#include "pager.h"

/*
 * Buffer Pool - In-memory page cache with LRU eviction
 *
 * Caches frequently accessed pages to reduce disk I/O.
 * Uses LRU (Least Recently Used) eviction policy.
 */

/* Default buffer pool size (number of pages) */
#define BUFFER_POOL_SIZE 100

/* Forward declarations */
typedef struct BufferPoolEntry BufferPoolEntry;
typedef struct BufferPool BufferPool;

/*
 * Buffer Pool Entry
 *
 * Represents one cached page in the buffer pool.
 * Forms a doubly-linked list for LRU tracking.
 */
struct BufferPoolEntry {
    page_num_t page_num;     /* Page number (INVALID_PAGE_NUM = empty slot) */
    Page page;               /* Cached page data */
    bool is_dirty;           /* Modified but not written to disk */
    bool is_pinned;          /* Pinned pages cannot be evicted */

    /* LRU doubly-linked list */
    BufferPoolEntry* prev;   /* More recently used */
    BufferPoolEntry* next;   /* Less recently used */
};

/*
 * Buffer Pool
 *
 * In-memory cache of pages with LRU eviction policy.
 */
struct BufferPool {
    Pager* pager;            /* Underlying pager for disk I/O */
    u32 size;                /* Pool capacity (number of entries) */
    BufferPoolEntry* entries;/* Array of pool entries */
    u32 count;               /* Number of cached pages */

    /* LRU doubly-linked list */
    BufferPoolEntry* lru_head; /* Most recently used */
    BufferPoolEntry* lru_tail; /* Least recently used */
};

/*
 * Initialize buffer pool
 *
 * Creates a buffer pool with the specified size.
 *
 * @param pager           Pager for disk I/O
 * @param size            Pool capacity (number of pages)
 * @param pool_out        Output pointer for created pool
 * @return                STATUS_SUCCESS or error code
 */
Status buffer_pool_init(Pager* pager, u32 size, BufferPool** pool_out);

/*
 * Destroy buffer pool
 *
 * Flushes all dirty pages and frees memory.
 *
 * @param pool  Buffer pool to destroy
 * @return      STATUS_SUCCESS or error code
 */
Status buffer_pool_destroy(BufferPool* pool);

/*
 * Get page from buffer pool
 *
 * Returns a pointer to the cached page. If not in cache, loads from disk
 * and evicts LRU page if necessary.
 *
 * @param pool      Buffer pool
 * @param page_num  Page number to get
 * @param page_out  Output pointer to cached page
 * @return          STATUS_SUCCESS or error code
 */
Status buffer_pool_get_page(BufferPool* pool, page_num_t page_num, Page** page_out);

/*
 * Mark page as dirty
 *
 * Marks a cached page as modified. Dirty pages are written to disk
 * on eviction or flush.
 *
 * @param pool      Buffer pool
 * @param page_num  Page number to mark dirty
 * @return          STATUS_SUCCESS or error code
 */
Status buffer_pool_mark_dirty(BufferPool* pool, page_num_t page_num);

/*
 * Flush all dirty pages
 *
 * Writes all modified pages to disk without evicting them.
 *
 * @param pool  Buffer pool
 * @return      STATUS_SUCCESS or error code
 */
Status buffer_pool_flush(BufferPool* pool);

/*
 * Flush specific page
 *
 * Writes a specific dirty page to disk if it's in the cache.
 *
 * @param pool      Buffer pool
 * @param page_num  Page number to flush
 * @return          STATUS_SUCCESS or error code
 */
Status buffer_pool_flush_page(BufferPool* pool, page_num_t page_num);

/*
 * Pin a page
 *
 * Pins a page in memory, preventing eviction.
 *
 * @param pool      Buffer pool
 * @param page_num  Page number to pin
 * @return          STATUS_SUCCESS or error code
 */
Status buffer_pool_pin_page(BufferPool* pool, page_num_t page_num);

/*
 * Unpin a page
 *
 * Unpins a previously pinned page, allowing eviction.
 *
 * @param pool      Buffer pool
 * @param page_num  Page number to unpin
 * @return          STATUS_SUCCESS or error code
 */
Status buffer_pool_unpin_page(BufferPool* pool, page_num_t page_num);

#endif /* MOJODB_BUFFER_POOL_H */
