/*
 * MojoDB Buffer Pool Implementation
 *
 * In-memory page cache with LRU eviction policy.
 */

#include "buffer_pool.h"
#include <stdlib.h>
#include <string.h>

/* ============================================================
 * Helper Functions - LRU List Management
 * ============================================================ */

/*
 * Remove entry from LRU list
 */
static void lru_remove(BufferPool* pool, BufferPoolEntry* entry) {
    if (entry->prev) {
        entry->prev->next = entry->next;
    } else {
        /* Entry is head */
        pool->lru_head = entry->next;
    }

    if (entry->next) {
        entry->next->prev = entry->prev;
    } else {
        /* Entry is tail */
        pool->lru_tail = entry->prev;
    }

    entry->prev = NULL;
    entry->next = NULL;
}

/*
 * Add entry to front of LRU list (most recently used)
 */
static void lru_add_front(BufferPool* pool, BufferPoolEntry* entry) {
    entry->next = pool->lru_head;
    entry->prev = NULL;

    if (pool->lru_head) {
        pool->lru_head->prev = entry;
    } else {
        /* List was empty */
        pool->lru_tail = entry;
    }

    pool->lru_head = entry;
}

/*
 * Touch entry (move to front of LRU list)
 */
static void lru_touch(BufferPool* pool, BufferPoolEntry* entry) {
    if (pool->lru_head == entry) {
        /* Already at head */
        return;
    }

    lru_remove(pool, entry);
    lru_add_front(pool, entry);
}

/* ============================================================
 * Helper Functions - Entry Management
 * ============================================================ */

/*
 * Find entry by page number
 *
 * Returns NULL if not found.
 */
static BufferPoolEntry* find_entry(BufferPool* pool, page_num_t page_num) {
    for (u32 i = 0; i < pool->size; i++) {
        if (pool->entries[i].page_num == page_num) {
            return &pool->entries[i];
        }
    }
    return NULL;
}

/*
 * Find empty entry slot
 *
 * Returns NULL if pool is full.
 */
static BufferPoolEntry* find_empty_slot(BufferPool* pool) {
    for (u32 i = 0; i < pool->size; i++) {
        if (pool->entries[i].page_num == INVALID_PAGE_NUM) {
            return &pool->entries[i];
        }
    }
    return NULL;
}

/*
 * Find victim for eviction (LRU, unpinned)
 *
 * Returns NULL if all pages are pinned.
 */
static BufferPoolEntry* find_victim(BufferPool* pool) {
    /* Start from tail (least recently used) */
    BufferPoolEntry* entry = pool->lru_tail;

    while (entry) {
        if (!entry->is_pinned) {
            return entry;
        }
        entry = entry->prev;
    }

    return NULL;  /* All pages pinned */
}

/*
 * Evict an entry
 *
 * Writes dirty page to disk, then marks entry as empty.
 */
static Status evict_entry(BufferPool* pool, BufferPoolEntry* entry) {
    /* Write dirty page to disk */
    if (entry->is_dirty) {
        Status s = _pager_write_page_internal(pool->pager, entry->page_num, &entry->page);
        if (s != STATUS_SUCCESS) {
            return s;
        }
        entry->is_dirty = false;
    }

    /* Remove from LRU list */
    lru_remove(pool, entry);

    /* Mark as empty */
    entry->page_num = INVALID_PAGE_NUM;
    pool->count--;

    return STATUS_SUCCESS;
}

/* ============================================================
 * Public API
 * ============================================================ */

/*
 * Initialize buffer pool
 */
Status buffer_pool_init(Pager* pager, u32 size, BufferPool** pool_out) {
    /* Validate parameters */
    if (!pager || !pool_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    if (size == 0) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Allocate buffer pool */
    BufferPool* pool = malloc(sizeof(BufferPool));
    if (!pool) {
        return STATUS_NO_MEMORY;
    }

    /* Allocate entries array */
    pool->entries = calloc(size, sizeof(BufferPoolEntry));
    if (!pool->entries) {
        free(pool);
        return STATUS_NO_MEMORY;
    }

    /* Initialize pool */
    pool->pager = pager;
    pool->size = size;
    pool->count = 0;
    pool->lru_head = NULL;
    pool->lru_tail = NULL;

    /* Initialize all entries as empty */
    for (u32 i = 0; i < size; i++) {
        pool->entries[i].page_num = INVALID_PAGE_NUM;
        pool->entries[i].is_dirty = false;
        pool->entries[i].is_pinned = false;
        pool->entries[i].prev = NULL;
        pool->entries[i].next = NULL;
    }

    *pool_out = pool;
    return STATUS_SUCCESS;
}

/*
 * Destroy buffer pool
 */
Status buffer_pool_destroy(BufferPool* pool) {
    if (!pool) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Flush all dirty pages */
    Status s = buffer_pool_flush(pool);
    if (s != STATUS_SUCCESS) {
        /* Continue cleanup even if flush fails */
    }

    /* Free memory */
    if (pool->entries) {
        free(pool->entries);
    }
    free(pool);

    return STATUS_SUCCESS;
}

/*
 * Get page from buffer pool
 */
Status buffer_pool_get_page(BufferPool* pool, page_num_t page_num, Page** page_out) {
    /* Validate parameters */
    if (!pool || !page_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Check if page is already cached */
    BufferPoolEntry* entry = find_entry(pool, page_num);
    if (entry) {
        /* Cache hit */
        lru_touch(pool, entry);
        *page_out = &entry->page;
        return STATUS_SUCCESS;
    }

    /* Cache miss - need to load from disk */

    /* Find empty slot */
    entry = find_empty_slot(pool);

    if (!entry) {
        /* Pool is full - evict LRU page */
        entry = find_victim(pool);
        if (!entry) {
            /* All pages pinned - cannot evict */
            return STATUS_NO_MEMORY;
        }

        /* Evict victim */
        Status s = evict_entry(pool, entry);
        if (s != STATUS_SUCCESS) {
            return s;
        }
    }

    /* Load page from disk */
    Status s = _pager_read_page_internal(pool->pager, page_num, &entry->page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* Initialize entry */
    entry->page_num = page_num;
    entry->is_dirty = false;
    entry->is_pinned = false;

    /* Add to LRU list */
    lru_add_front(pool, entry);
    pool->count++;

    *page_out = &entry->page;
    return STATUS_SUCCESS;
}

/*
 * Mark page as dirty
 */
Status buffer_pool_mark_dirty(BufferPool* pool, page_num_t page_num) {
    if (!pool) {
        return STATUS_INVALID_ARGUMENT;
    }

    BufferPoolEntry* entry = find_entry(pool, page_num);
    if (!entry) {
        return STATUS_INVALID_ARGUMENT;  /* Page not in cache */
    }

    entry->is_dirty = true;
    return STATUS_SUCCESS;
}

/*
 * Flush all dirty pages
 */
Status buffer_pool_flush(BufferPool* pool) {
    if (!pool) {
        return STATUS_INVALID_ARGUMENT;
    }

    for (u32 i = 0; i < pool->size; i++) {
        BufferPoolEntry* entry = &pool->entries[i];

        if (entry->page_num != INVALID_PAGE_NUM && entry->is_dirty) {
            Status s = _pager_write_page_internal(pool->pager, entry->page_num, &entry->page);
            if (s != STATUS_SUCCESS) {
                return s;
            }
            entry->is_dirty = false;
        }
    }

    return STATUS_SUCCESS;
}

/*
 * Flush specific page
 */
Status buffer_pool_flush_page(BufferPool* pool, page_num_t page_num) {
    if (!pool) {
        return STATUS_INVALID_ARGUMENT;
    }

    BufferPoolEntry* entry = find_entry(pool, page_num);
    if (!entry) {
        return STATUS_SUCCESS;  /* Not in cache, nothing to flush */
    }

    if (entry->is_dirty) {
        Status s = _pager_write_page_internal(pool->pager, entry->page_num, &entry->page);
        if (s != STATUS_SUCCESS) {
            return s;
        }
        entry->is_dirty = false;
    }

    return STATUS_SUCCESS;
}

/*
 * Pin a page
 */
Status buffer_pool_pin_page(BufferPool* pool, page_num_t page_num) {
    if (!pool) {
        return STATUS_INVALID_ARGUMENT;
    }

    BufferPoolEntry* entry = find_entry(pool, page_num);
    if (!entry) {
        return STATUS_INVALID_ARGUMENT;  /* Page not in cache */
    }

    entry->is_pinned = true;
    return STATUS_SUCCESS;
}

/*
 * Unpin a page
 */
Status buffer_pool_unpin_page(BufferPool* pool, page_num_t page_num) {
    if (!pool) {
        return STATUS_INVALID_ARGUMENT;
    }

    BufferPoolEntry* entry = find_entry(pool, page_num);
    if (!entry) {
        return STATUS_INVALID_ARGUMENT;  /* Page not in cache */
    }

    entry->is_pinned = false;
    return STATUS_SUCCESS;
}
