/**
 * Mini LevelDB - LRU Cache Tests
 * 
 * 测试 LRU 缓存淘汰策略
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/kvstore.h"
#include "../include/error_codes.h"

#define TEST_DB_FILE "test_lru.db"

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

/* 测试：缓存容量限制 */
static int test_cache_capacity(void) {
    printf("\n--- test_cache_capacity ---\n");
    cleanup();
    
    /* 设置小缓存容量 */
    kvstore_config_t config = {
        .cache_capacity = 5,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 插入5个条目 */
    for (int i = 0; i < 5; i++) {
        char key[32], value[32];
        snprintf(key, sizeof(key), "key%d", i);
        snprintf(value, sizeof(value), "value%d", i);
        kv_put(store, key, value);
    }
    
    TEST_ASSERT(kv_size(store) == 5, "size should be 5");
    
    /* 插入第6个，应该淘汰最久未使用的 key0 */
    kv_put(store, "key5", "value5");
    
    /* 缓存大小仍然是5 */
    TEST_ASSERT(kv_size(store) == 5, "size should still be 5 after eviction");
    
    /* key5 应该在缓存中 */
    char* v5 = kv_get(store, "key5");
    TEST_ASSERT(v5 != NULL && strcmp(v5, "value5") == 0, "key5 should be in cache");
    free(v5);
    
    kv_close(store);
    return 0;
}

/* 测试：LRU 访问顺序 */
static int test_lru_order(void) {
    printf("\n--- test_lru_order ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 3,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 插入 A, B, C */
    kv_put(store, "A", "valueA");
    kv_put(store, "B", "valueB");
    kv_put(store, "C", "valueC");
    
    /* 此时顺序应为：C(最近) -> B -> A(最久) */
    
    /* 访问 A，使其成为最近访问 */
    char* vA = kv_get(store, "A");
    TEST_ASSERT(vA != NULL, "A should exist");
    free(vA);
    
    /* 此时顺序应为：A(最近) -> C -> B(最久) */
    
    /* 插入 D，应该淘汰 B */
    kv_put(store, "D", "valueD");
    
    /* A 应该存在（刚访问过） */
    vA = kv_get(store, "A");
    TEST_ASSERT(vA != NULL, "A should still exist (was accessed)");
    free(vA);
    
    /* C 应该存在 */
    char* vC = kv_get(store, "C");
    TEST_ASSERT(vC != NULL, "C should exist");
    free(vC);
    
    /* D 应该存在 */
    char* vD = kv_get(store, "D");
    TEST_ASSERT(vD != NULL, "D should exist");
    free(vD);
    
    kv_close(store);
    return 0;
}

/* 测试：更新不改变缓存大小 */
static int test_update_no_eviction(void) {
    printf("\n--- test_update_no_eviction ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 3,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 插入3个条目 */
    kv_put(store, "key1", "value1");
    kv_put(store, "key2", "value2");
    kv_put(store, "key3", "value3");
    
    TEST_ASSERT(kv_size(store) == 3, "size should be 3");
    
    /* 更新已存在的 key */
    kv_put(store, "key1", "updated1");
    
    /* 大小不变 */
    TEST_ASSERT(kv_size(store) == 3, "size should still be 3 after update");
    
    /* 验证更新成功 */
    char* v1 = kv_get(store, "key1");
    TEST_ASSERT(v1 != NULL && strcmp(v1, "updated1") == 0, "value should be updated");
    free(v1);
    
    /* 所有原有 key 都应该存在 */
    char* v2 = kv_get(store, "key2");
    char* v3 = kv_get(store, "key3");
    TEST_ASSERT(v2 != NULL, "key2 should exist");
    TEST_ASSERT(v3 != NULL, "key3 should exist");
    free(v2);
    free(v3);
    
    kv_close(store);
    return 0;
}

/* 测试：大量数据插入 */
static int test_large_dataset(void) {
    printf("\n--- test_large_dataset ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 插入1000个条目 */
    for (int i = 0; i < 1000; i++) {
        char key[32], value[32];
        snprintf(key, sizeof(key), "key%04d", i);
        snprintf(value, sizeof(value), "value%04d", i);
        int ret = kv_put(store, key, value);
        if (ret != KV_SUCCESS) {
            printf("FAIL: put key%04d failed with error %d\n", i, ret);
            kv_close(store);
            return -1;
        }
    }
    
    /* 缓存大小应该是100 */
    TEST_ASSERT(kv_size(store) == 100, "cache size should be 100");
    
    /* 最近的100个 key 应该在缓存中 */
    for (int i = 900; i < 1000; i++) {
        char key[32], expected_value[32];
        snprintf(key, sizeof(key), "key%04d", i);
        snprintf(expected_value, sizeof(expected_value), "value%04d", i);
        
        char* value = kv_get(store, key);
        if (!value || strcmp(value, expected_value) != 0) {
            printf("FAIL: key%04d not found or wrong value\n", i);
            free(value);
            kv_close(store);
            return -1;
        }
        free(value);
    }
    
    tests_run++;
    tests_passed++;
    printf("PASS: recent 100 keys should be accessible\n");
    
    kv_close(store);
    return 0;
}

/* 测试：删除后缓存更新 */
static int test_delete_cache_update(void) {
    printf("\n--- test_delete_cache_update ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 5,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 插入5个条目 */
    for (int i = 0; i < 5; i++) {
        char key[32], value[32];
        snprintf(key, sizeof(key), "key%d", i);
        snprintf(value, sizeof(value), "value%d", i);
        kv_put(store, key, value);
    }
    
    TEST_ASSERT(kv_size(store) == 5, "size should be 5");
    
    /* 删除一个 */
    kv_delete(store, "key2");
    
    TEST_ASSERT(kv_size(store) == 4, "size should be 4 after delete");
    
    /* 现在可以插入新的而不淘汰 */
    kv_put(store, "new_key", "new_value");
    
    TEST_ASSERT(kv_size(store) == 5, "size should be 5 again");
    
    /* 验证所有预期的 key 都存在 */
    TEST_ASSERT(kv_exists(store, "key0") == 1, "key0 should exist");
    TEST_ASSERT(kv_exists(store, "key1") == 1, "key1 should exist");
    TEST_ASSERT(kv_exists(store, "key2") == 0, "key2 should not exist");
    TEST_ASSERT(kv_exists(store, "key3") == 1, "key3 should exist");
    TEST_ASSERT(kv_exists(store, "key4") == 1, "key4 should exist");
    TEST_ASSERT(kv_exists(store, "new_key") == 1, "new_key should exist");
    
    kv_close(store);
    return 0;
}

int main(void) {
    printf("=== Mini LevelDB LRU Cache Tests ===\n");
    
    int failed = 0;
    
    if (test_cache_capacity() != 0) failed++;
    if (test_lru_order() != 0) failed++;
    if (test_update_no_eviction() != 0) failed++;
    if (test_large_dataset() != 0) failed++;
    if (test_delete_cache_update() != 0) failed++;
    
    cleanup();
    
    printf("\n=== Test Summary ===\n");
    printf("Tests run: %d\n", tests_run);
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_run - tests_passed);
    
    return failed > 0 ? 1 : 0;
}
