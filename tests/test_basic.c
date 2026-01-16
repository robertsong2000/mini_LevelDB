/**
 * Mini LevelDB - Basic Functionality Tests
 * 
 * 测试基本的 put/get/delete 操作
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "../include/kvstore.h"
#include "../include/error_codes.h"

#define TEST_DB_FILE "test_basic.db"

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

/* 测试：打开和关闭数据库 */
static int test_open_close(void) {
    printf("\n--- test_open_close ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    kv_close(store);
    TEST_ASSERT(1, "kv_close should not crash");
    
    return 0;
}

/* 测试：基本 put 和 get */
static int test_put_get(void) {
    printf("\n--- test_put_get ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 测试 put */
    int ret = kv_put(store, "key1", "value1");
    TEST_ASSERT(ret == KV_SUCCESS, "kv_put should succeed");
    
    /* 测试 get */
    char* value = kv_get(store, "key1");
    TEST_ASSERT(value != NULL, "kv_get should return value");
    TEST_ASSERT(strcmp(value, "value1") == 0, "kv_get should return correct value");
    free(value);
    
    /* 测试不存在的 key */
    value = kv_get(store, "nonexistent");
    TEST_ASSERT(value == NULL, "kv_get should return NULL for nonexistent key");
    
    kv_close(store);
    return 0;
}

/* 测试：更新已存在的 key */
static int test_update(void) {
    printf("\n--- test_update ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 插入 */
    kv_put(store, "key1", "value1");
    
    /* 更新 */
    int ret = kv_put(store, "key1", "value2");
    TEST_ASSERT(ret == KV_SUCCESS, "kv_put update should succeed");
    
    /* 验证 */
    char* value = kv_get(store, "key1");
    TEST_ASSERT(value != NULL, "kv_get should return value");
    TEST_ASSERT(strcmp(value, "value2") == 0, "value should be updated");
    free(value);
    
    kv_close(store);
    return 0;
}

/* 测试：删除操作 */
static int test_delete(void) {
    printf("\n--- test_delete ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 插入并删除 */
    kv_put(store, "key1", "value1");
    
    int ret = kv_delete(store, "key1");
    TEST_ASSERT(ret == KV_SUCCESS, "kv_delete should succeed");
    
    /* 验证已删除 */
    char* value = kv_get(store, "key1");
    TEST_ASSERT(value == NULL, "kv_get should return NULL after delete");
    
    /* 删除不存在的 key */
    ret = kv_delete(store, "nonexistent");
    TEST_ASSERT(ret == KV_ERR_NOT_FOUND, "kv_delete should return NOT_FOUND");
    
    kv_close(store);
    return 0;
}

/* 测试：空字符串 */
static int test_empty_string(void) {
    printf("\n--- test_empty_string ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 空 key */
    int ret = kv_put(store, "", "value");
    TEST_ASSERT(ret == KV_SUCCESS, "put with empty key should succeed");
    
    char* value = kv_get(store, "");
    TEST_ASSERT(value != NULL && strcmp(value, "value") == 0, "get empty key should work");
    free(value);
    
    /* 空 value */
    ret = kv_put(store, "key", "");
    TEST_ASSERT(ret == KV_SUCCESS, "put with empty value should succeed");
    
    value = kv_get(store, "key");
    TEST_ASSERT(value != NULL && strcmp(value, "") == 0, "get empty value should work");
    free(value);
    
    kv_close(store);
    return 0;
}

/* 测试：长字符串边界 */
static int test_length_limits(void) {
    printf("\n--- test_length_limits ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 创建最大长度的 key */
    char* max_key = (char*)malloc(KV_MAX_KEY_LEN + 1);
    memset(max_key, 'k', KV_MAX_KEY_LEN);
    max_key[KV_MAX_KEY_LEN] = '\0';
    
    int ret = kv_put(store, max_key, "value");
    TEST_ASSERT(ret == KV_SUCCESS, "put with max length key should succeed");
    
    char* value = kv_get(store, max_key);
    TEST_ASSERT(value != NULL, "get max length key should work");
    free(value);
    
    /* 创建超过限制的 key */
    char* too_long_key = (char*)malloc(KV_MAX_KEY_LEN + 2);
    memset(too_long_key, 'k', KV_MAX_KEY_LEN + 1);
    too_long_key[KV_MAX_KEY_LEN + 1] = '\0';
    
    ret = kv_put(store, too_long_key, "value");
    TEST_ASSERT(ret == KV_ERR_KEY_TOO_LONG, "put with too long key should fail");
    
    free(max_key);
    free(too_long_key);
    
    kv_close(store);
    return 0;
}

/* 测试：批量操作 */
static int test_batch_operate(void) {
    printf("\n--- test_batch_operate ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* 批量插入 */
    operation_t ops[3] = {
        {OP_PUT, "batch1", "value1"},
        {OP_PUT, "batch2", "value2"},
        {OP_PUT, "batch3", "value3"}
    };
    
    int ret = kv_batch_operate(store, ops, 3);
    TEST_ASSERT(ret == KV_SUCCESS, "batch_operate should succeed");
    
    /* 验证 */
    char* v1 = kv_get(store, "batch1");
    char* v2 = kv_get(store, "batch2");
    char* v3 = kv_get(store, "batch3");
    
    TEST_ASSERT(v1 && strcmp(v1, "value1") == 0, "batch1 should exist");
    TEST_ASSERT(v2 && strcmp(v2, "value2") == 0, "batch2 should exist");
    TEST_ASSERT(v3 && strcmp(v3, "value3") == 0, "batch3 should exist");
    
    free(v1);
    free(v2);
    free(v3);
    
    /* 批量混合操作 */
    operation_t ops2[2] = {
        {OP_DELETE, "batch1", NULL},
        {OP_PUT, "batch4", "value4"}
    };
    
    ret = kv_batch_operate(store, ops2, 2);
    TEST_ASSERT(ret == KV_SUCCESS, "mixed batch should succeed");
    
    v1 = kv_get(store, "batch1");
    char* v4 = kv_get(store, "batch4");
    
    TEST_ASSERT(v1 == NULL, "batch1 should be deleted");
    TEST_ASSERT(v4 && strcmp(v4, "value4") == 0, "batch4 should exist");
    
    free(v4);
    
    kv_close(store);
    return 0;
}

/* 测试：kv_size 和 kv_exists */
static int test_size_exists(void) {
    printf("\n--- test_size_exists ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    TEST_ASSERT(kv_size(store) == 0, "initial size should be 0");
    
    kv_put(store, "key1", "value1");
    TEST_ASSERT(kv_size(store) == 1, "size should be 1 after put");
    TEST_ASSERT(kv_exists(store, "key1") == 1, "key1 should exist");
    TEST_ASSERT(kv_exists(store, "key2") == 0, "key2 should not exist");
    
    kv_put(store, "key2", "value2");
    TEST_ASSERT(kv_size(store) == 2, "size should be 2");
    
    kv_delete(store, "key1");
    TEST_ASSERT(kv_size(store) == 1, "size should be 1 after delete");
    TEST_ASSERT(kv_exists(store, "key1") == 0, "key1 should not exist after delete");
    
    kv_close(store);
    return 0;
}

/* 测试：NULL 参数处理 */
static int test_null_params(void) {
    printf("\n--- test_null_params ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    kvstore_t* store = kv_open(&config);
    TEST_ASSERT(store != NULL, "kv_open should succeed");
    
    /* NULL key */
    int ret = kv_put(store, NULL, "value");
    TEST_ASSERT(ret == KV_ERR_NULL_PARAM, "put with NULL key should fail");
    
    char* value = kv_get(store, NULL);
    TEST_ASSERT(value == NULL, "get with NULL key should return NULL");
    
    ret = kv_delete(store, NULL);
    TEST_ASSERT(ret == KV_ERR_NULL_PARAM, "delete with NULL key should fail");
    
    /* NULL store */
    ret = kv_put(NULL, "key", "value");
    TEST_ASSERT(ret == KV_ERR_NULL_PARAM, "put with NULL store should fail");
    
    value = kv_get(NULL, "key");
    TEST_ASSERT(value == NULL, "get with NULL store should return NULL");
    
    kv_close(store);
    return 0;
}

int main(void) {
    printf("=== Mini LevelDB Basic Tests ===\n");
    
    int failed = 0;
    
    if (test_open_close() != 0) failed++;
    if (test_put_get() != 0) failed++;
    if (test_update() != 0) failed++;
    if (test_delete() != 0) failed++;
    if (test_empty_string() != 0) failed++;
    if (test_length_limits() != 0) failed++;
    if (test_batch_operate() != 0) failed++;
    if (test_size_exists() != 0) failed++;
    if (test_null_params() != 0) failed++;
    
    cleanup();
    
    printf("\n=== Test Summary ===\n");
    printf("Tests run: %d\n", tests_run);
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_run - tests_passed);
    
    return failed > 0 ? 1 : 0;
}
