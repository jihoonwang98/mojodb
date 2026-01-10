#ifndef MOJODB_PAGER_H
#define MOJODB_PAGER_H

#include "common.h"
#include <stdbool.h>

/* Forward declaration for BufferPool */
typedef struct BufferPool BufferPool;

/*
 * MojoDB Pager Layer
 *
 * This header defines page structures, types, and pager operations
 * for the storage engine.
 */

/* ============================================================
 * Page Constants
 * ============================================================ */

#define PAGE_SIZE 4096  /* Fixed page size in bytes (4KB) */

/* ============================================================
 * Page Types
 * ============================================================ */

typedef enum {
    PAGE_TYPE_METADATA,       /* Database metadata (page 0) */
    PAGE_TYPE_TABLE_LEAF,     /* B-tree leaf node for table data */
    PAGE_TYPE_TABLE_INTERNAL, /* B-tree internal node for table */
    PAGE_TYPE_INDEX_LEAF,     /* B-tree leaf node for index */
    PAGE_TYPE_INDEX_INTERNAL  /* B-tree internal node for index */
} PageType;

/* ============================================================
 * Page Number Type
 * ============================================================ */

typedef u32 page_num_t;

#define INVALID_PAGE_NUM ((page_num_t)-1)

/* ============================================================
 * Page Flags
 * ============================================================ */

#define PAGE_FLAG_DIRTY   0x01  /* Page has been modified */
#define PAGE_FLAG_PINNED  0x02  /* Page is pinned in memory */

/* ============================================================
 * Header Size Constants
 * ============================================================ */

#define PAGE_HEADER_SIZE              8
#define BTREE_NODE_HEADER_SIZE        6
#define LEAF_NODE_SIBLING_SIZE        4   /* Next leaf pointer for cursor support */
#define INTERNAL_NODE_HEADER_SIZE     4
#define LEAF_NODE_HEADER_SIZE        18   /* PAGE_HEADER + BTREE_NODE_HEADER + LEAF_NODE_SIBLING */
#define INTERNAL_NODE_HEADER_TOTAL   18   /* PAGE_HEADER + BTREE_NODE_HEADER + INTERNAL_NODE_HEADER */

/* ============================================================
 * Usable Space Constants
 * ============================================================ */

#define LEAF_NODE_USABLE_SIZE       (PAGE_SIZE - LEAF_NODE_HEADER_SIZE)      /* 4078 bytes */
#define INTERNAL_NODE_USABLE_SIZE   (PAGE_SIZE - INTERNAL_NODE_HEADER_TOTAL) /* 4078 bytes */

/* ============================================================
 * Cell Pointer
 * ============================================================ */

typedef u16 CellPointer;
#define CELL_POINTER_SIZE sizeof(CellPointer)  /* 2 bytes */

/* ============================================================
 * Page Header Structure (8 bytes)
 * Common header for all page types
 * ============================================================ */

typedef struct __attribute__((packed)) {
    u8  page_type;           /* PageType enum value (1 byte) */
    u8  flags;               /* Page flags (1 byte) */
    u16 cell_count;          /* Number of cells in this page (2 bytes) */
    u16 cell_content_offset; /* Start offset of cell content area (2 bytes) */
    u16 free_block_offset;   /* Offset of first free block, 0 if none (2 bytes) */
} PageHeader;

/* ============================================================
 * B-tree Node Header (6 bytes)
 * Extended header for B-tree nodes (after PageHeader)
 * ============================================================ */

typedef struct __attribute__((packed)) {
    u8  is_root;             /* Is this the root node? (1 byte) */
    u8  reserved;            /* Reserved for alignment (1 byte) */
    page_num_t parent;       /* Parent page number (4 bytes) */
} BTreeNodeHeader;

/* ============================================================
 * Internal Node Header (4 bytes)
 * Additional header for internal nodes only (after BTreeNodeHeader)
 * ============================================================ */

typedef struct __attribute__((packed)) {
    page_num_t right_child;  /* Rightmost child page number (4 bytes) */
} InternalNodeHeader;

/* ============================================================
 * Free Block Structure (4 bytes)
 * For tracking free space within a page
 * ============================================================ */

typedef struct __attribute__((packed)) {
    u16 next_offset;         /* Offset of next free block (0 if last) */
    u16 size;                /* Size of this free block (including header) */
} FreeBlock;

#define FREE_BLOCK_HEADER_SIZE sizeof(FreeBlock)  /* 4 bytes */
#define MIN_FREE_BLOCK_SIZE    4                  /* Minimum free block size */

/* ============================================================
 * Metadata Page Structure (4096 bytes)
 * Always stored at page 0
 * ============================================================ */

typedef struct __attribute__((packed)) {
    /* Common page header (8 bytes) */
    PageHeader header;

    /* Database identification (12 bytes) */
    u32 magic;               /* MOJODB_MAGIC (0x4D4F4A4F) */
    u16 version;             /* File format version */
    u16 page_size;           /* Page size (4096) */
    u32 schema_version;      /* Schema version (increments on DDL) */

    /* Page management (12 bytes) */
    page_num_t page_count;       /* Total number of pages */
    page_num_t freelist_head;    /* First page in free list */
    page_num_t freelist_count;   /* Number of pages in free list */

    /* Root page pointers (8 bytes) */
    page_num_t schema_root;      /* Root page of schema table */
    page_num_t first_table_root; /* Root page of first user table (temporary) */

    /* Reserved space for future use */
    u8 reserved[PAGE_SIZE - 8 - 12 - 12 - 8];  /* 4056 bytes */
} MetadataPage;

/* ============================================================
 * Page Union (4096 bytes)
 * Represents a generic page that can be interpreted as any type
 * ============================================================ */

typedef union {
    u8 raw[PAGE_SIZE];                      /* Raw byte array */

    struct __attribute__((packed)) {
        PageHeader header;
        u8 body[PAGE_SIZE - PAGE_HEADER_SIZE];
    } generic;

    MetadataPage metadata;                  /* Metadata page interpretation */

    /* Table leaf page (B-tree leaf node) */
    struct __attribute__((packed)) {
        PageHeader header;                  /* 8 bytes */
        BTreeNodeHeader btree_header;       /* 6 bytes */
        page_num_t next_leaf;               /* 4 bytes - next leaf for cursor (P1.16) */
        u8 cell_pointers[PAGE_SIZE - LEAF_NODE_HEADER_SIZE];
    } table_leaf;

    /* Table internal page (B-tree internal node) */
    struct __attribute__((packed)) {
        PageHeader header;                  /* 8 bytes */
        BTreeNodeHeader btree_header;       /* 6 bytes */
        InternalNodeHeader internal_header; /* 4 bytes */
        u8 cell_pointers[PAGE_SIZE - INTERNAL_NODE_HEADER_TOTAL];
    } table_internal;
} Page;

/* ============================================================
 * Pager Structure
 * Manages file I/O and page allocation
 * ============================================================ */

typedef struct {
    int fd;                      /* File descriptor */
    char* filename;              /* Database file path */
    page_num_t page_count;       /* Total number of pages */
    page_num_t freelist_head;    /* First page in free list */
    page_num_t freelist_count;   /* Number of pages in free list */
    BufferPool* buffer_pool;     /* In-memory page cache (P1.8) */
} Pager;

/* ============================================================
 * Compile-time Size Validation
 * ============================================================ */

_Static_assert(sizeof(PageHeader) == 8, "PageHeader must be 8 bytes");
_Static_assert(sizeof(BTreeNodeHeader) == 6, "BTreeNodeHeader must be 6 bytes");
_Static_assert(sizeof(InternalNodeHeader) == 4, "InternalNodeHeader must be 4 bytes");
_Static_assert(sizeof(FreeBlock) == 4, "FreeBlock must be 4 bytes");
_Static_assert(sizeof(MetadataPage) == PAGE_SIZE, "MetadataPage must be PAGE_SIZE bytes");
_Static_assert(sizeof(Page) == PAGE_SIZE, "Page must be PAGE_SIZE bytes");

/* ============================================================
 * Pager Functions (P1.5 - Initialization/Shutdown)
 * ============================================================ */

/*
 * Open or create a database file
 *
 * @param filename   Path to the database file
 * @param pager_out  Output pointer for created Pager
 * @return           STATUS_SUCCESS or error code
 */
Status pager_open(const char* filename, Pager** pager_out);

/*
 * Close pager and release resources
 * Flushes all dirty pages before closing
 *
 * @param pager  Pager to close
 * @return       STATUS_SUCCESS or error code
 */
Status pager_close(Pager* pager);

/* ============================================================
 * Pager Functions (P1.6 - Read/Write)
 * ============================================================ */

/*
 * Read a page from disk
 *
 * @param pager     Pager instance
 * @param page_num  Page number to read
 * @param page_out  Buffer to store the page (must be PAGE_SIZE)
 * @return          STATUS_SUCCESS or error code
 */
Status pager_read_page(Pager* pager, page_num_t page_num, Page* page_out);

/*
 * Write a page to disk
 *
 * @param pager     Pager instance
 * @param page_num  Page number to write
 * @param page      Page data to write
 * @return          STATUS_SUCCESS or error code
 */
Status pager_write_page(Pager* pager, page_num_t page_num, const Page* page);

/*
 * Internal I/O functions (used by buffer pool)
 * These perform direct disk I/O without buffering
 */
Status _pager_read_page_internal(Pager* pager, page_num_t page_num, Page* page_out);
Status _pager_write_page_internal(Pager* pager, page_num_t page_num, const Page* page);

/* ============================================================
 * Pager Functions (P1.7 - Free Page Management)
 * ============================================================ */

/*
 * Allocate a new page
 * Returns a page from free list or extends the file
 *
 * @param pager        Pager instance
 * @param page_num_out Output for allocated page number
 * @return             STATUS_SUCCESS or error code
 */
Status pager_allocate_page(Pager* pager, page_num_t* page_num_out);

/*
 * Free a page and add it to the free list
 *
 * @param pager     Pager instance
 * @param page_num  Page number to free
 * @return          STATUS_SUCCESS or error code
 */
Status pager_free_page(Pager* pager, page_num_t page_num);

/*
 * Get total page count
 *
 * @param pager  Pager instance
 * @return       Total number of pages
 */
page_num_t pager_get_page_count(Pager* pager);

/* ============================================================
 * Page Helper Functions
 * ============================================================ */

/*
 * Initialize a page with the specified type
 *
 * @param page       Page to initialize
 * @param page_type  Type of page
 * @param page_num   Page number
 */
void page_init(Page* page, PageType page_type, page_num_t page_num);

/*
 * Initialize a metadata page (for new database)
 *
 * @param meta  Metadata page to initialize
 */
void metadata_page_init(MetadataPage* meta);

/*
 * Initialize a leaf node page
 *
 * @param page      Page to initialize
 * @param page_num  Page number
 * @param is_root   Whether this is the root node
 * @param parent    Parent page number (INVALID_PAGE_NUM if root)
 */
void leaf_node_init(Page* page, page_num_t page_num,
                    bool is_root, page_num_t parent);

/*
 * Initialize an internal node page
 *
 * @param page        Page to initialize
 * @param page_num    Page number
 * @param is_root     Whether this is the root node
 * @param parent      Parent page number (INVALID_PAGE_NUM if root)
 * @param right_child Rightmost child page number
 */
void internal_node_init(Page* page, page_num_t page_num,
                        bool is_root, page_num_t parent,
                        page_num_t right_child);

#endif /* MOJODB_PAGER_H */
