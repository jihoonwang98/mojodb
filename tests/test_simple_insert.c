/*
 * Simple test for variable-length B-tree insert/search
 */

#include "unity.h"
#include "btree.h"
#include "pager.h"
#include <stdlib.h>
#include <string.h>

void setUp(void) {}
void tearDown(void) {}

void test_simple_insert_search(void) {
    // Create pager
    Pager* pager = NULL;
    Status s = pager_open("test_simple.db", &pager);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, s);

    // Create B-tree
    BTree* btree = NULL;
    s = btree_init(pager, &btree);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, s);

    // Simple payload: just 8 bytes
    u8 payload[8] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    u32 payload_size = 8;

    // Insert
    s = btree_insert(btree, 42, payload, payload_size);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, s);

    // Search
    u8* retrieved_payload = NULL;
    u32 retrieved_size = 0;
    s = btree_search(btree, 42, &retrieved_payload, &retrieved_size);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, s);
    TEST_ASSERT_EQUAL(payload_size, retrieved_size);
    TEST_ASSERT_EQUAL_MEMORY(payload, retrieved_payload, payload_size);

    free(retrieved_payload);

    // Cleanup
    btree_close(btree);
    pager_close(pager);
    remove("test_simple.db");
}

void test_multiple_inserts(void) {
    // Create pager
    Pager* pager = NULL;
    Status s = pager_open("test_multi.db", &pager);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, s);

    // Create B-tree
    BTree* btree = NULL;
    s = btree_init(pager, &btree);
    TEST_ASSERT_EQUAL(STATUS_SUCCESS, s);

    // Insert 10 rows
    for (int i = 0; i < 10; i++) {
        u8 payload[16];
        memset(payload, i, 16);
        s = btree_insert(btree, i, payload, 16);
        TEST_ASSERT_EQUAL(STATUS_SUCCESS, s);
    }

    // Search all
    for (int i = 0; i < 10; i++) {
        u8* retrieved_payload = NULL;
        u32 retrieved_size = 0;
        s = btree_search(btree, i, &retrieved_payload, &retrieved_size);
        TEST_ASSERT_EQUAL(STATUS_SUCCESS, s);
        TEST_ASSERT_EQUAL(16, retrieved_size);

        // Verify payload
        for (int j = 0; j < 16; j++) {
            TEST_ASSERT_EQUAL(i, retrieved_payload[j]);
        }

        free(retrieved_payload);
    }

    // Cleanup
    btree_close(btree);
    pager_close(pager);
    remove("test_multi.db");
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_simple_insert_search);
    RUN_TEST(test_multiple_inserts);

    return UNITY_END();
}
