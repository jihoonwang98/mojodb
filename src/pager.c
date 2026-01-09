/*
 * MojoDB Pager Implementation
 *
 * Manages low-level page I/O and file operations.
 */

#define _POSIX_C_SOURCE 200809L

#include "pager.h"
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
    }

    /* Initialize freelist (will be managed in P1.7) */
    pager->freelist_head = INVALID_PAGE_NUM;
    pager->freelist_count = 0;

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
