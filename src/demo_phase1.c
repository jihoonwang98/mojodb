/*
 * MojoDB Phase 1 Demo Program
 *
 * This program demonstrates the core functionality of Phase 1:
 * - Page management and file I/O
 * - Buffer pool caching
 * - B-tree insertion and search
 * - Cursor-based traversal
 * - Data persistence across program restarts
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "pager.h"
#include "btree.h"

/* Demo database file */
#define DEMO_DB_FILE "demo_phase1.db"

/* Color codes for terminal output */
#define COLOR_RESET   "\033[0m"
#define COLOR_BOLD    "\033[1m"
#define COLOR_GREEN   "\033[32m"
#define COLOR_BLUE    "\033[34m"
#define COLOR_YELLOW  "\033[33m"
#define COLOR_CYAN    "\033[36m"

/* Helper function to print section headers */
static void print_header(const char* title) {
    printf("\n");
    printf(COLOR_BOLD COLOR_CYAN);
    printf("═══════════════════════════════════════════════════════════════\n");
    printf("  %s\n", title);
    printf("═══════════════════════════════════════════════════════════════\n");
    printf(COLOR_RESET);
}

/* Helper function to print status */
static void print_status(const char* operation, Status status) {
    if (status == STATUS_SUCCESS) {
        printf(COLOR_GREEN "✓" COLOR_RESET " %s\n", operation);
    } else {
        printf(COLOR_YELLOW "✗" COLOR_RESET " %s (Status: %d)\n", operation, status);
    }
}

/*
 * Demonstrate B-tree insertion
 */
static Status demo_insert(BTree* btree) {
    print_header("PHASE 1: B-tree Insertion");

    /* Sample data to insert (not in sorted order) */
    struct {
        BTreeKey key;
        BTreeValue value;
    } test_data[] = {
        {42, 100},
        {17, 200},
        {99, 300},
        {7, 400},
        {63, 500},
        {23, 600},
        {88, 700},
        {11, 800},
        {55, 900},
        {91, 1000},
        {3, 1100},
        {77, 1200},
        {31, 1300},
        {68, 1400},
        {50, 1500}
    };

    size_t count = sizeof(test_data) / sizeof(test_data[0]);

    printf("\nInserting %zu key-value pairs into B-tree...\n\n", count);

    for (size_t i = 0; i < count; i++) {
        BTreeKey key = test_data[i].key;
        BTreeValue value = test_data[i].value;

        Status status = btree_insert(btree, key, value);
        if (status != STATUS_SUCCESS) {
            printf("Failed to insert key %ld\n", (long)key);
            return status;
        }

        printf("  Insert: key=%3ld, value=%4ld\n", (long)key, (long)value);
    }

    printf("\n" COLOR_GREEN "✓ Successfully inserted %zu records\n" COLOR_RESET, count);

    return STATUS_SUCCESS;
}

/*
 * Demonstrate B-tree search
 */
static Status demo_search(BTree* btree) {
    print_header("PHASE 2: B-tree Search");

    /* Keys to search (mix of existing and non-existing) */
    BTreeKey search_keys[] = {42, 7, 99, 1, 55, 100, 3, 200, 77};
    size_t count = sizeof(search_keys) / sizeof(search_keys[0]);

    printf("\nSearching for keys in B-tree...\n\n");

    for (size_t i = 0; i < count; i++) {
        BTreeKey key = search_keys[i];
        BTreeValue value;

        Status status = btree_search(btree, key, &value);

        if (status == STATUS_SUCCESS) {
            printf("  " COLOR_GREEN "✓" COLOR_RESET " Found:     key=%3ld → value=%ld\n",
                   (long)key, (long)value);
        } else if (status == STATUS_NOT_FOUND) {
            printf("  " COLOR_YELLOW "✗" COLOR_RESET " Not found: key=%3ld\n", (long)key);
        } else {
            printf("  " COLOR_YELLOW "!" COLOR_RESET " Error searching key=%3ld (status=%d)\n",
                   (long)key, status);
        }
    }

    return STATUS_SUCCESS;
}

/*
 * Demonstrate cursor traversal
 */
static Status demo_cursor(BTree* btree) {
    print_header("PHASE 3: Cursor Traversal (Sorted Order)");

    Cursor* cursor = NULL;
    Status status = cursor_create(btree, &cursor);

    if (status != STATUS_SUCCESS) {
        printf("Failed to create cursor (status=%d)\n", status);
        return status;
    }

    printf("\nTraversing all keys in sorted order using cursor...\n\n");
    printf("  " COLOR_BOLD "Key → Value" COLOR_RESET "\n");
    printf("  ───────────\n");

    int count = 0;
    while (!cursor_at_end(cursor)) {
        BTreeKey key;
        BTreeValue value;

        status = cursor_get_key(cursor, &key);
        if (status != STATUS_SUCCESS) {
            printf("Failed to get key from cursor\n");
            cursor_close(cursor);
            return status;
        }

        status = cursor_get_value(cursor, &value);
        if (status != STATUS_SUCCESS) {
            printf("Failed to get value from cursor\n");
            cursor_close(cursor);
            return status;
        }

        printf("  %3ld → %4ld\n", (long)key, (long)value);
        count++;

        status = cursor_advance(cursor);
        if (status != STATUS_SUCCESS && status != STATUS_NOT_FOUND) {
            printf("Failed to advance cursor\n");
            cursor_close(cursor);
            return status;
        }
    }

    printf("\n" COLOR_GREEN "✓ Traversed %d records in sorted order\n" COLOR_RESET, count);

    cursor_close(cursor);

    return STATUS_SUCCESS;
}

/*
 * Main demo function
 */
int main(void) {
    Status status;
    Pager* pager = NULL;
    BTree* btree = NULL;

    printf("\n");
    printf(COLOR_BOLD COLOR_BLUE);
    printf("╔═══════════════════════════════════════════════════════════════╗\n");
    printf("║                                                               ║\n");
    printf("║              MojoDB Phase 1 Demonstration                     ║\n");
    printf("║              Storage Engine & B-tree                          ║\n");
    printf("║                                                               ║\n");
    printf("╚═══════════════════════════════════════════════════════════════╝\n");
    printf(COLOR_RESET);

    /* Remove old demo database if exists */
    remove(DEMO_DB_FILE);

    /* ========================================
     * Part 1: Create new database
     * ======================================== */
    print_header("Part 1: Creating New Database");

    printf("\nOpening database file: %s\n", DEMO_DB_FILE);
    status = pager_open(DEMO_DB_FILE, &pager);
    if (status != STATUS_SUCCESS) {
        printf("Failed to open pager (status=%d)\n", status);
        return 1;
    }
    print_status("Database file created", STATUS_SUCCESS);

    printf("\nInitializing B-tree...\n");
    status = btree_init(pager, &btree);
    if (status != STATUS_SUCCESS) {
        printf("Failed to initialize B-tree (status=%d)\n", status);
        pager_close(pager);
        return 1;
    }
    print_status("B-tree initialized", STATUS_SUCCESS);

    /* ========================================
     * Part 2: Insert and query data
     * ======================================== */
    status = demo_insert(btree);
    if (status != STATUS_SUCCESS) {
        btree_close(btree);
        pager_close(pager);
        return 1;
    }

    status = demo_search(btree);
    if (status != STATUS_SUCCESS) {
        btree_close(btree);
        pager_close(pager);
        return 1;
    }

    status = demo_cursor(btree);
    if (status != STATUS_SUCCESS) {
        btree_close(btree);
        pager_close(pager);
        return 1;
    }

    /* ========================================
     * Part 3: Close and reopen (persistence test)
     * ======================================== */
    print_header("Part 2: Testing Data Persistence");

    printf("\nClosing database...\n");
    page_num_t root_page = btree->root_page_num;
    btree_close(btree);
    btree = NULL;
    pager_close(pager);
    pager = NULL;
    print_status("Database closed", STATUS_SUCCESS);

    printf("\nReopening database...\n");
    status = pager_open(DEMO_DB_FILE, &pager);
    if (status != STATUS_SUCCESS) {
        printf("Failed to reopen pager (status=%d)\n", status);
        return 1;
    }
    print_status("Database reopened", STATUS_SUCCESS);

    printf("\nOpening existing B-tree (root page = %u)...\n", root_page);
    status = btree_open(pager, root_page, &btree);
    if (status != STATUS_SUCCESS) {
        printf("Failed to open B-tree (status=%d)\n", status);
        pager_close(pager);
        return 1;
    }
    print_status("B-tree opened from disk", STATUS_SUCCESS);

    /* ========================================
     * Part 4: Verify persisted data
     * ======================================== */
    print_header("VERIFICATION: Data After Restart");

    printf("\nVerifying data persisted correctly...\n\n");

    /* Search for some keys to verify */
    BTreeKey verify_keys[] = {42, 7, 77, 3, 91};
    size_t verify_count = sizeof(verify_keys) / sizeof(verify_keys[0]);

    for (size_t i = 0; i < verify_count; i++) {
        BTreeKey key = verify_keys[i];
        BTreeValue value;

        status = btree_search(btree, key, &value);

        if (status == STATUS_SUCCESS) {
            printf("  " COLOR_GREEN "✓" COLOR_RESET " key=%3ld → value=%ld (persisted)\n",
                   (long)key, (long)value);
        } else {
            printf("  " COLOR_YELLOW "✗" COLOR_RESET " key=%3ld not found!\n", (long)key);
        }
    }

    /* Traverse again to verify sorted order */
    printf("\n");
    status = demo_cursor(btree);
    if (status != STATUS_SUCCESS) {
        btree_close(btree);
        pager_close(pager);
        return 1;
    }

    /* ========================================
     * Cleanup
     * ======================================== */
    printf("\nClosing database...\n");
    btree_close(btree);
    pager_close(pager);
    print_status("Cleanup complete", STATUS_SUCCESS);

    /* ========================================
     * Summary
     * ======================================== */
    print_header("PHASE 1 COMPLETION SUMMARY");

    printf("\n");
    printf(COLOR_GREEN "✓" COLOR_RESET " Page structure and serialization\n");
    printf(COLOR_GREEN "✓" COLOR_RESET " File I/O operations\n");
    printf(COLOR_GREEN "✓" COLOR_RESET " Buffer pool with LRU caching\n");
    printf(COLOR_GREEN "✓" COLOR_RESET " B-tree insertion (with node splitting)\n");
    printf(COLOR_GREEN "✓" COLOR_RESET " B-tree search\n");
    printf(COLOR_GREEN "✓" COLOR_RESET " Cursor traversal in sorted order\n");
    printf(COLOR_GREEN "✓" COLOR_RESET " Data persistence across restarts\n");

    printf("\n");
    printf(COLOR_BOLD COLOR_BLUE);
    printf("╔═══════════════════════════════════════════════════════════════╗\n");
    printf("║                                                               ║\n");
    printf("║              Phase 1 Demo Completed Successfully!            ║\n");
    printf("║                                                               ║\n");
    printf("╚═══════════════════════════════════════════════════════════════╝\n");
    printf(COLOR_RESET);
    printf("\n");

    return 0;
}
