/*
 * MojoDB Pager Implementation
 *
 * Manages low-level page I/O and file operations.
 */

#define _POSIX_C_SOURCE 200809L

#include "pager.h"
#include "buffer_pool.h"
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

/*
 * Open or create a database file
 *
 * Creates a new Pager instance and opens the database file.
 * If the file doesn't exist, creates it and initializes page 0 with metadata.
 * If the file exists, reads and validates the metadata page.
 *
 * @param filename   Path to the database file
 * @param pager_out  Output pointer for created Pager instance
 * @return           STATUS_SUCCESS or error code
 */
Status pager_open(const char* filename, Pager** pager_out) {
    /* Validate parameters */
    if (!filename || !pager_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Allocate Pager structure */
    Pager* pager = malloc(sizeof(Pager));
    if (!pager) {
        return STATUS_NO_MEMORY;
    }

    /* Open file (create if doesn't exist) */
    pager->fd = open(filename, O_RDWR | O_CREAT, 0644);
    if (pager->fd < 0) {
        free(pager);
        return STATUS_IO_ERROR;
    }

    /* Store filename */
    pager->filename = strdup(filename);
    if (!pager->filename) {
        close(pager->fd);
        free(pager);
        return STATUS_NO_MEMORY;
    }

    /* Check file size */
    off_t file_size = lseek(pager->fd, 0, SEEK_END);

    if (file_size == 0) {
        /* New file: initialize metadata page */
        Page metadata_page = {0};
        metadata_page.metadata.header.page_type = PAGE_TYPE_METADATA;
        metadata_page.metadata.magic = MOJODB_MAGIC;
        metadata_page.metadata.version = MOJODB_VERSION;
        metadata_page.metadata.page_size = PAGE_SIZE;
        metadata_page.metadata.page_count = 1;
        metadata_page.metadata.freelist_head = INVALID_PAGE_NUM;
        metadata_page.metadata.freelist_count = 0;
        metadata_page.metadata.schema_root = INVALID_PAGE_NUM;
        metadata_page.metadata.first_table_root = INVALID_PAGE_NUM;

        /* Write page 0 */
        lseek(pager->fd, 0, SEEK_SET);
        ssize_t written = write(pager->fd, &metadata_page, PAGE_SIZE);
        if (written != PAGE_SIZE) {
            close(pager->fd);
            free(pager->filename);
            free(pager);
            return STATUS_IO_ERROR;
        }

        pager->page_count = 1;
        pager->freelist_head = INVALID_PAGE_NUM;
        pager->freelist_count = 0;
    } else {
        /* Existing file: read metadata page */
        Page metadata_page;
        lseek(pager->fd, 0, SEEK_SET);
        ssize_t bytes_read = read(pager->fd, &metadata_page, PAGE_SIZE);

        if (bytes_read != PAGE_SIZE) {
            close(pager->fd);
            free(pager->filename);
            free(pager);
            return STATUS_IO_ERROR;
        }

        /* Validate magic number */
        if (metadata_page.metadata.magic != MOJODB_MAGIC) {
            close(pager->fd);
            free(pager->filename);
            free(pager);
            return STATUS_CORRUPTION;
        }

        pager->page_count = metadata_page.metadata.page_count;
        pager->freelist_head = metadata_page.metadata.freelist_head;
        pager->freelist_count = metadata_page.metadata.freelist_count;
    }

    /* Initialize buffer pool (P1.9) */
    Status s = buffer_pool_init(pager, BUFFER_POOL_SIZE, &pager->buffer_pool);
    if (s != STATUS_SUCCESS) {
        close(pager->fd);
        free(pager->filename);
        free(pager);
        return s;
    }

    *pager_out = pager;
    return STATUS_SUCCESS;
}

/*
 * Close pager and release resources
 *
 * Closes the file descriptor and frees all allocated memory.
 *
 * @param pager  Pager instance to close
 * @return       STATUS_SUCCESS or error code
 */
Status pager_close(Pager* pager) {
    if (!pager) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Destroy buffer pool (flushes dirty pages) (P1.9) */
    Status s = STATUS_SUCCESS;
    if (pager->buffer_pool) {
        s = buffer_pool_destroy(pager->buffer_pool);
        if (s != STATUS_SUCCESS) {
            /* Continue cleanup even if buffer pool destroy fails */
        }
    }

    /* Update metadata page before closing (after buffer pool flush) */
    Page meta;
    s = _pager_read_page_internal(pager, 0, &meta);
    if (s == STATUS_SUCCESS) {
        meta.metadata.page_count = pager->page_count;
        meta.metadata.freelist_head = pager->freelist_head;
        meta.metadata.freelist_count = pager->freelist_count;

        _pager_write_page_internal(pager, 0, &meta);
    }

    /* Close file descriptor */
    if (pager->fd >= 0) {
        close(pager->fd);
    }

    /* Free allocated memory */
    if (pager->filename) {
        free(pager->filename);
    }
    free(pager);

    return STATUS_SUCCESS;
}

/*
 * Read a page from disk (internal - direct I/O)
 *
 * Reads a page at the specified page number from the database file.
 * Uses lseek() to position to the correct offset and read() for I/O.
 * This function is used internally by buffer pool for cache misses.
 *
 * @param pager     Pager instance
 * @param page_num  Page number to read (0-indexed)
 * @param page_out  Output buffer for page data
 * @return          STATUS_SUCCESS or error code
 */
Status _pager_read_page_internal(Pager* pager, page_num_t page_num, Page* page_out) {
    /* Validate parameters */
    if (!pager || !page_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Calculate file offset */
    off_t offset = (off_t)page_num * PAGE_SIZE;

    /* Seek to page position */
    if (lseek(pager->fd, offset, SEEK_SET) != offset) {
        return STATUS_IO_ERROR;
    }

    /* Read page data */
    ssize_t bytes_read = read(pager->fd, page_out, PAGE_SIZE);
    if (bytes_read != PAGE_SIZE) {
        /* EOF or partial read */
        return STATUS_IO_ERROR;
    }

    return STATUS_SUCCESS;
}

/*
 * Read a page (public API - uses buffer pool)
 *
 * Reads a page through the buffer pool for caching benefits.
 * If the page is cached, returns immediately. Otherwise loads from disk.
 *
 * @param pager     Pager instance
 * @param page_num  Page number to read (0-indexed)
 * @param page_out  Output buffer for page data
 * @return          STATUS_SUCCESS or error code
 */
Status pager_read_page(Pager* pager, page_num_t page_num, Page* page_out) {
    if (!pager || !page_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Get page from buffer pool */
    Page* cached_page;
    Status s = buffer_pool_get_page(pager->buffer_pool, page_num, &cached_page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* Copy to output buffer */
    memcpy(page_out, cached_page, sizeof(Page));

    return STATUS_SUCCESS;
}

/*
 * Write a page to disk (internal - direct I/O)
 *
 * Writes a page to the specified page number in the database file.
 * Uses lseek() to position to the correct offset and write() for I/O.
 * Extends the file if necessary when writing beyond current file size.
 * This function is used internally by buffer pool for dirty page write-back.
 *
 * @param pager     Pager instance
 * @param page_num  Page number to write (0-indexed)
 * @param page      Page data to write
 * @return          STATUS_SUCCESS or error code
 */
Status _pager_write_page_internal(Pager* pager, page_num_t page_num, const Page* page) {
    /* Validate parameters */
    if (!pager || !page) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Calculate file offset */
    off_t offset = (off_t)page_num * PAGE_SIZE;

    /* Seek to page position */
    if (lseek(pager->fd, offset, SEEK_SET) != offset) {
        return STATUS_IO_ERROR;
    }

    /* Write page data */
    ssize_t bytes_written = write(pager->fd, page, PAGE_SIZE);
    if (bytes_written != PAGE_SIZE) {
        return STATUS_IO_ERROR;
    }

    /* Update page count if necessary */
    page_num_t new_page_count = page_num + 1;
    if (new_page_count > pager->page_count) {
        pager->page_count = new_page_count;

        /* Update metadata page with new page_count */
        Page metadata_page;

        /* Read current metadata */
        if (lseek(pager->fd, 0, SEEK_SET) != 0) {
            return STATUS_IO_ERROR;
        }
        if (read(pager->fd, &metadata_page, PAGE_SIZE) != PAGE_SIZE) {
            return STATUS_IO_ERROR;
        }

        /* Update page_count */
        metadata_page.metadata.page_count = pager->page_count;

        /* Write back metadata */
        if (lseek(pager->fd, 0, SEEK_SET) != 0) {
            return STATUS_IO_ERROR;
        }
        if (write(pager->fd, &metadata_page, PAGE_SIZE) != PAGE_SIZE) {
            return STATUS_IO_ERROR;
        }
    }

    return STATUS_SUCCESS;
}

/*
 * Write a page (public API - uses buffer pool)
 *
 * Writes a page through the buffer pool with write-back caching.
 * The page is marked as dirty and will be written to disk on eviction or flush.
 * For new pages beyond current file size, writes directly to disk.
 *
 * @param pager     Pager instance
 * @param page_num  Page number to write (0-indexed)
 * @param page      Page data to write
 * @return          STATUS_SUCCESS or error code
 */
Status pager_write_page(Pager* pager, page_num_t page_num, const Page* page) {
    if (!pager || !page) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* If writing beyond current file, use direct I/O (page doesn't exist yet) */
    if (page_num >= pager->page_count) {
        return _pager_write_page_internal(pager, page_num, page);
    }

    /* Try to get page from buffer pool */
    Page* cached_page;
    Status s = buffer_pool_get_page(pager->buffer_pool, page_num, &cached_page);
    if (s != STATUS_SUCCESS) {
        /* If buffer pool fails (page not readable, pool full, etc.), use direct I/O */
        return _pager_write_page_internal(pager, page_num, page);
    }

    /* Copy data to cached page */
    memcpy(cached_page, page, sizeof(Page));

    /* Mark as dirty */
    s = buffer_pool_mark_dirty(pager->buffer_pool, page_num);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    return STATUS_SUCCESS;
}

/*
 * Allocate a new page
 *
 * Returns the next available page number. If there are freed pages in the
 * freelist, reuses them (LIFO order). Otherwise, extends the file by
 * incrementing page_count.
 *
 * @param pager         Pager instance
 * @param page_num_out  Output pointer for allocated page number
 * @return              STATUS_SUCCESS or error code
 */
Status pager_allocate_page(Pager* pager, page_num_t* page_num_out) {
    /* Validate parameters */
    if (!pager || !page_num_out) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Check if freelist has available pages */
    if (pager->freelist_head != INVALID_PAGE_NUM) {
        /* Reuse a freed page */
        page_num_t allocated_page = pager->freelist_head;

        /* Read the freed page to get next pointer */
        Page page;
        Status s = pager_read_page(pager, allocated_page, &page);
        if (s != STATUS_SUCCESS) {
            return s;
        }

        /* Next free page is stored in first 4 bytes */
        page_num_t next_free;
        memcpy(&next_free, page.raw, sizeof(page_num_t));

        /* Update freelist head */
        pager->freelist_head = next_free;
        pager->freelist_count--;

        /* Update metadata page */
        Page metadata_page;
        if (lseek(pager->fd, 0, SEEK_SET) != 0) {
            return STATUS_IO_ERROR;
        }
        if (read(pager->fd, &metadata_page, PAGE_SIZE) != PAGE_SIZE) {
            return STATUS_IO_ERROR;
        }

        metadata_page.metadata.freelist_head = pager->freelist_head;
        metadata_page.metadata.freelist_count = pager->freelist_count;

        if (lseek(pager->fd, 0, SEEK_SET) != 0) {
            return STATUS_IO_ERROR;
        }
        if (write(pager->fd, &metadata_page, PAGE_SIZE) != PAGE_SIZE) {
            return STATUS_IO_ERROR;
        }

        *page_num_out = allocated_page;
        return STATUS_SUCCESS;
    } else {
        /* No free pages: allocate new page by extending file */
        page_num_t new_page = pager->page_count;
        pager->page_count++;

        /* Update metadata page */
        Page metadata_page;
        if (lseek(pager->fd, 0, SEEK_SET) != 0) {
            return STATUS_IO_ERROR;
        }
        if (read(pager->fd, &metadata_page, PAGE_SIZE) != PAGE_SIZE) {
            return STATUS_IO_ERROR;
        }

        metadata_page.metadata.page_count = pager->page_count;

        if (lseek(pager->fd, 0, SEEK_SET) != 0) {
            return STATUS_IO_ERROR;
        }
        if (write(pager->fd, &metadata_page, PAGE_SIZE) != PAGE_SIZE) {
            return STATUS_IO_ERROR;
        }

        *page_num_out = new_page;
        return STATUS_SUCCESS;
    }
}

/*
 * Free a page
 *
 * Marks a page as freed by adding it to the freelist. The page number is
 * pushed onto the freelist (LIFO), and the page itself stores the previous
 * freelist head in its first 4 bytes.
 *
 * @param pager     Pager instance
 * @param page_num  Page number to free
 * @return          STATUS_SUCCESS or error code
 */
Status pager_free_page(Pager* pager, page_num_t page_num) {
    /* Validate parameters */
    if (!pager) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Cannot free metadata page */
    if (page_num == 0) {
        return STATUS_INVALID_ARGUMENT;
    }

    /* Prepare freed page: store current freelist head as next pointer */
    Page page = {0};
    memcpy(page.raw, &pager->freelist_head, sizeof(page_num_t));

    /* Write the freed page */
    Status s = pager_write_page(pager, page_num, &page);
    if (s != STATUS_SUCCESS) {
        return s;
    }

    /* Update freelist */
    pager->freelist_head = page_num;
    pager->freelist_count++;

    /* Update metadata page */
    Page metadata_page;
    if (lseek(pager->fd, 0, SEEK_SET) != 0) {
        return STATUS_IO_ERROR;
    }
    if (read(pager->fd, &metadata_page, PAGE_SIZE) != PAGE_SIZE) {
        return STATUS_IO_ERROR;
    }

    metadata_page.metadata.freelist_head = pager->freelist_head;
    metadata_page.metadata.freelist_count = pager->freelist_count;

    if (lseek(pager->fd, 0, SEEK_SET) != 0) {
        return STATUS_IO_ERROR;
    }
    if (write(pager->fd, &metadata_page, PAGE_SIZE) != PAGE_SIZE) {
        return STATUS_IO_ERROR;
    }

    return STATUS_SUCCESS;
}

/*
 * Get total page count
 *
 * Returns the total number of pages in the database file, including
 * the metadata page and any freed pages.
 *
 * @param pager  Pager instance
 * @return       Total page count, or 0 if pager is NULL
 */
page_num_t pager_get_page_count(Pager* pager) {
    if (!pager) {
        return 0;
    }
    return pager->page_count;
}
