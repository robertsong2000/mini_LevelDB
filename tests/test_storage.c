/**
 * Mini LevelDB - Storage Persistence Tests
 * 
 * 测试数据持久化和恢复功能
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/kvstore.h"
#include "../include/error_codes.h"

#define TEST_DB_FILE "test_storage.db"

/* 测试计数器 */
static int tests_run = 0;
static int tests_passed = 0;

/* 测试宏 */
#define TEST_ASSERT(condition, message) \
    do { \
        tests_run++; \
        if (!(condition)) { \
            printf("FAIL: %s\n", message); \
            return -1; \
        } else { \
            tests_passed++; \
            printf("PASS: %s\n", message); \
        } \
    } while(0)

/* 清理测试文件 */
static void cleanup(void) {
    remove(TEST_DB_FILE);
    remove(TEST_DB_FILE ".tmp");
}

/* 测试：数据持久化和恢复 */
static int test_persistence(void) {
    printf("\n--- test_persistence ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    /* 第一次打开，写入数据 */
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    kv_put(store, "persist1", "value1");
    kv_put(store, "persist2", "value2");
    kv_put(store, "persist3", "value3");
    
    /* 关闭（会自动刷盘） */
    kv_close(store);
    
    /* 重新打开 */
    store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed on reopen");
    
    /* 验证数据恢复 */
    char* v1 = kv_get(store, "persist1");
    char* v2 = kv_get(store, "persist2");
    char* v3 = kv_get(store, "persist3");
    
    TEST_ASSERT(v1 != NULL && strcmp(v1, "value1") == 0, "persist1 should be restored");
    TEST_ASSERT(v2 != NULL && strcmp(v2, "value2") == 0, "persist2 should be restored");
    TEST_ASSERT(v3 != NULL && strcmp(v3, "value3") == 0, "persist3 should be restored");
    
    free(v1);
    free(v2);
    free(v3);
    
    kv_close(store);
    return 0;
}

/* 测试：手动刷盘 */
static int test_manual_flush(void) {
    printf("\n--- test_manual_flush ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 写入数据 */
    kv_put(store, "flush1", "data1");
    kv_put(store, "flush2", "data2");
    
    /* 手动刷盘 */
    int ret = kv_flush(store);
    TEST_ASSERT(ret == KV_SUCCESS, "kv_flush should succeed");
    
    /* 继续写入 */
    kv_put(store, "flush3", "data3");
    
    /* 再次刷盘 */
    ret = kv_flush(store);
    TEST_ASSERT(ret == KV_SUCCESS, "second kv_flush should succeed");
    
    kv_close(store);
    
    /* 重新打开验证 */
    store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    char* v1 = kv_get(store, "flush1");
    char* v2 = kv_get(store, "flush2");
    char* v3 = kv_get(store, "flush3");
    
    TEST_ASSERT(v1 && strcmp(v1, "data1") == 0, "flush1 should exist");
    TEST_ASSERT(v2 && strcmp(v2, "data2") == 0, "flush2 should exist");
    TEST_ASSERT(v3 && strcmp(v3, "data3") == 0, "flush3 should exist");
    
    free(v1);
    free(v2);
    free(v3);
    
    kv_close(store);
    return 0;
}

/* 测试：删除的数据不应该恢复 */
static int test_delete_persistence(void) {
    printf("\n--- test_delete_persistence ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 写入并删除 */
    kv_put(store, "delete_me", "will_be_deleted");
    kv_put(store, "keep_me", "should_persist");
    kv_delete(store, "delete_me");
    
    kv_close(store);
    
    /* 重新打开 */
    store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 验证 */
    char* deleted = kv_get(store, "delete_me");
    char* kept = kv_get(store, "keep_me");
    
    TEST_ASSERT(deleted == NULL, "deleted key should not be restored");
    TEST_ASSERT(kept && strcmp(kept, "should_persist") == 0, "kept key should be restored");
    
    free(kept);
    
    kv_close(store);
    return 0;
}

/* 测试：更新后的数据应该保持最新值 */
static int test_update_persistence(void) {
    printf("\n--- test_update_persistence ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 写入并更新 */
    kv_put(store, "update_key", "old_value");
    kv_put(store, "update_key", "new_value");
    
    kv_close(store);
    
    /* 重新打开 */
    store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 验证最新值 */
    char* value = kv_get(store, "update_key");
    TEST_ASSERT(value && strcmp(value, "new_value") == 0, "should get latest value");
    free(value);
    
    kv_close(store);
    return 0;
}

/* 测试：大量数据持久化 */
static int test_large_data_persistence(void) {
    printf("\n--- test_large_data_persistence ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 50, /* 小缓存，强制部分数据只在磁盘 */
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 写入200个条目 */
    for (int i = 0; i < 200; i++) {
        char key[32], value[32];
        snprintf(key, sizeof(key), "large%04d", i);
        snprintf(value, sizeof(value), "data%04d", i);
        kv_put(store, key, value);
    }
    
    kv_close(store);
    
    /* 重新打开 */
    store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 验证部分数据 */
    int verified = 0;
    for (int i = 0; i < 200; i += 10) {
        char key[32], expected[32];
        snprintf(key, sizeof(key), "large%04d", i);
        snprintf(expected, sizeof(expected), "data%04d", i);
        
        char* value = kv_get(store, key);
        if (value && strcmp(value, expected) == 0) {
            verified++;
        }
        free(value);
    }
    
    TEST_ASSERT(verified == 20, "all sampled keys should be restored");
    
    kv_close(store);
    return 0;
}

/* 测试：空数据库文件 */
static int test_empty_database(void) {
    printf("\n--- test_empty_database ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    /* 打开新数据库 */
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    TEST_ASSERT(kv_size(store) == 0, "new database should be empty");
    
    kv_close(store);
    
    /* 重新打开空数据库 */
    store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed for empty db");
    TEST_ASSERT(kv_size(store) == 0, "empty database should remain empty");
    
    kv_close(store);
    return 0;
}

/* 测试：多次 flush */
static int test_multiple_flush(void) {
    printf("\n--- test_multiple_flush ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 多轮写入和刷盘 */
    for (int round = 0; round < 5; round++) {
        for (int i = 0; i < 10; i++) {
            char key[32], value[32];
            snprintf(key, sizeof(key), "round%d_key%d", round, i);
            snprintf(value, sizeof(value), "value%d_%d", round, i);
            kv_put(store, key, value);
        }
        
        int ret = kv_flush(store);
        if (ret != KV_SUCCESS) {
            printf("FAIL: flush round %d failed\n", round);
            kv_close(store);
            return -1;
        }
    }
    
    tests_run++;
    tests_passed++;
    printf("PASS: multiple flush rounds should succeed\n");
    
    kv_close(store);
    
    /* 验证 */
    store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    TEST_ASSERT(kv_size(store) == 50, "should have 50 keys");
    
    kv_close(store);
    return 0;
}

int main(void) {
    printf("=== Mini LevelDB Storage Tests ===\n");
    
    int failed = 0;
    
    if (test_persistence() != 0) failed++;
    if (test_manual_flush() != 0) failed++;
    if (test_delete_persistence() != 0) failed++;
    if (test_update_persistence() != 0) failed++;
    if (test_large_data_persistence() != 0) failed++;
    if (test_empty_database() != 0) failed++;
    if (test_multiple_flush() != 0) failed++;
    
    cleanup();
    
    printf("\n=== Test Summary ===\n");
    printf("Tests run: %d\n", tests_run);
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_run - tests_passed);
    
    return failed > 0 ? 1 : 0;
}
