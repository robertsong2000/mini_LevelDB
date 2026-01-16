/**
 * Mini LevelDB - Thread Safety Tests
 * 
 * 测试多线程并发访问
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include "../include/kvstore.h"
#include "../include/error_codes.h"

#define TEST_DB_FILE "test_thread.db"
#define NUM_THREADS 10
#define OPS_PER_THREAD 100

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

/* 全局存储引擎 */
static kvstore_t* g_store = NULL;

/* 线程函数：并发写入 */
static void* thread_write(void* arg) {
    int thread_id = *(int*)arg;
    
    for (int i = 0; i < OPS_PER_THREAD; i++) {
        char key[64], value[64];
        snprintf(key, sizeof(key), "thread%d_key%d", thread_id, i);
        snprintf(value, sizeof(value), "thread%d_value%d", thread_id, i);
        
        int ret = kv_put(g_store, key, value);
        if (ret != KV_SUCCESS) {
            printf("Thread %d: put failed at %d with error %d\n", thread_id, i, ret);
            return (void*)(long)-1;
        }
    }
    
    return (void*)(long)0;
}

/* 线程函数：并发读取 */
static void* thread_read(void* arg) {
    (void)arg; /* 未使用 */
    int found = 0;
    
    for (int i = 0; i < OPS_PER_THREAD; i++) {
        char key[64];
        snprintf(key, sizeof(key), "shared_key%d", i % 10);
        
        char* value = kv_get(g_store, key);
        if (value) {
            found++;
            free(value);
        }
    }
    
    /* 返回找到的数量 */
    return (void*)(long)found;
}

/* 线程函数：混合读写 */
static void* thread_mixed(void* arg) {
    int thread_id = *(int*)arg;
    
    for (int i = 0; i < OPS_PER_THREAD; i++) {
        char key[64], value[64];
        snprintf(key, sizeof(key), "mixed_t%d_k%d", thread_id, i);
        snprintf(value, sizeof(value), "mixed_v%d_%d", thread_id, i);
        
        /* 交替读写 */
        if (i % 2 == 0) {
            kv_put(g_store, key, value);
        } else {
            char* v = kv_get(g_store, key);
            free(v);
        }
    }
    
    return (void*)(long)0;
}

/* 线程函数：删除指定范围的key */
static void* thread_delete(void* arg) {
    int start = *(int*)arg;
    for (int i = start; i < start + 20; i++) {
        char key[64];
        snprintf(key, sizeof(key), "delete_key%d", i);
        kv_delete(g_store, key);
    }
    return NULL;
}

/* 线程函数：压力测试 */
static void* thread_stress(void* arg) {
    int id = *(int*)arg;
    for (int i = 0; i < 500; i++) {
        char key[64], value[64];
        snprintf(key, sizeof(key), "stress_%d_%d", id, i);
        snprintf(value, sizeof(value), "stress_val_%d_%d", id, i);
        
        /* 随机操作 */
        int op = (id + i) % 3;
        if (op == 0) {
            kv_put(g_store, key, value);
        } else if (op == 1) {
            char* v = kv_get(g_store, key);
            free(v);
        } else {
            kv_delete(g_store, key);
        }
    }
    return NULL;
}

/* 测试：并发写入 */
static int test_concurrent_write(void) {
    printf("\n--- test_concurrent_write ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 500,
        .db_path = TEST_DB_FILE
    };
    
    g_store = kv_open(&config);
    TEST_ASSERT(g_store != NULL, "kv_open should succeed");
    
    pthread_t threads[NUM_THREADS];
    int thread_ids[NUM_THREADS];
    
    /* 启动写线程 */
    for (int i = 0; i < NUM_THREADS; i++) {
        thread_ids[i] = i;
        pthread_create(&threads[i], NULL, thread_write, &thread_ids[i]);
    }
    
    /* 等待所有线程完成 */
    int all_success = 1;
    for (int i = 0; i < NUM_THREADS; i++) {
        void* ret;
        pthread_join(threads[i], &ret);
        if ((long)ret != 0) {
            all_success = 0;
        }
    }
    
    TEST_ASSERT(all_success, "all write threads should succeed");
    
    /* 验证部分数据 */
    int verified = 0;
    for (int t = 0; t < NUM_THREADS; t++) {
        for (int i = 0; i < 5; i++) { /* 每个线程验证5个 */
            char key[64], expected[64];
            snprintf(key, sizeof(key), "thread%d_key%d", t, i);
            snprintf(expected, sizeof(expected), "thread%d_value%d", t, i);
            
            char* value = kv_get(g_store, key);
            if (value && strcmp(value, expected) == 0) {
                verified++;
            }
            free(value);
        }
    }
    
    TEST_ASSERT(verified == NUM_THREADS * 5, "sampled data should be correct");
    
    kv_close(g_store);
    g_store = NULL;
    return 0;
}

/* 测试：并发读写 */
static int test_concurrent_read_write(void) {
    printf("\n--- test_concurrent_read_write ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 200,
        .db_path = TEST_DB_FILE
    };
    
    g_store = kv_open(&config);
    TEST_ASSERT(g_store != NULL, "kv_open should succeed");
    
    /* 先写入一些共享数据 */
    for (int i = 0; i < 10; i++) {
        char key[64], value[64];
        snprintf(key, sizeof(key), "shared_key%d", i);
        snprintf(value, sizeof(value), "shared_value%d", i);
        kv_put(g_store, key, value);
    }
    
    pthread_t write_threads[NUM_THREADS / 2];
    pthread_t read_threads[NUM_THREADS / 2];
    int write_ids[NUM_THREADS / 2];
    int read_ids[NUM_THREADS / 2];
    
    /* 启动写线程 */
    for (int i = 0; i < NUM_THREADS / 2; i++) {
        write_ids[i] = i + 100; /* 不同的ID避免冲突 */
        pthread_create(&write_threads[i], NULL, thread_write, &write_ids[i]);
    }
    
    /* 启动读线程 */
    for (int i = 0; i < NUM_THREADS / 2; i++) {
        read_ids[i] = i;
        pthread_create(&read_threads[i], NULL, thread_read, &read_ids[i]);
    }
    
    /* 等待完成 */
    int write_success = 1;
    for (int i = 0; i < NUM_THREADS / 2; i++) {
        void* ret;
        pthread_join(write_threads[i], &ret);
        if ((long)ret != 0) {
            write_success = 0;
        }
    }
    
    long total_reads = 0;
    for (int i = 0; i < NUM_THREADS / 2; i++) {
        void* ret;
        pthread_join(read_threads[i], &ret);
        total_reads += (long)ret;
    }
    
    TEST_ASSERT(write_success, "all write threads should succeed");
    TEST_ASSERT(total_reads > 0, "read threads should find some data");
    
    printf("  Total successful reads: %ld\n", total_reads);
    
    kv_close(g_store);
    g_store = NULL;
    return 0;
}

/* 测试：混合操作 */
static int test_mixed_operations(void) {
    printf("\n--- test_mixed_operations ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 300,
        .db_path = TEST_DB_FILE
    };
    
    g_store = kv_open(&config);
    TEST_ASSERT(g_store != NULL, "kv_open should succeed");
    
    pthread_t threads[NUM_THREADS];
    int thread_ids[NUM_THREADS];
    
    /* 启动混合操作线程 */
    for (int i = 0; i < NUM_THREADS; i++) {
        thread_ids[i] = i;
        pthread_create(&threads[i], NULL, thread_mixed, &thread_ids[i]);
    }
    
    /* 等待完成 */
    int all_success = 1;
    for (int i = 0; i < NUM_THREADS; i++) {
        void* ret;
        pthread_join(threads[i], &ret);
        if ((long)ret != 0) {
            all_success = 0;
        }
    }
    
    TEST_ASSERT(all_success, "all mixed operation threads should complete");
    
    kv_close(g_store);
    g_store = NULL;
    return 0;
}

/* 测试：并发删除 */
static int test_concurrent_delete(void) {
    printf("\n--- test_concurrent_delete ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 200,
        .db_path = TEST_DB_FILE
    };
    
    g_store = kv_open(&config);
    TEST_ASSERT(g_store != NULL, "kv_open should succeed");
    
    /* 写入测试数据 */
    for (int i = 0; i < 100; i++) {
        char key[64], value[64];
        snprintf(key, sizeof(key), "delete_key%d", i);
        snprintf(value, sizeof(value), "delete_value%d", i);
        kv_put(g_store, key, value);
    }
    
    pthread_t threads[5];
    int starts[5] = {0, 20, 40, 60, 80};
    
    /* 并发删除 */
    for (int i = 0; i < 5; i++) {
        pthread_create(&threads[i], NULL, thread_delete, &starts[i]);
    }
    
    for (int i = 0; i < 5; i++) {
        pthread_join(threads[i], NULL);
    }
    
    /* 验证所有数据已删除 */
    int remaining = 0;
    for (int i = 0; i < 100; i++) {
        char key[64];
        snprintf(key, sizeof(key), "delete_key%d", i);
        if (kv_exists(g_store, key)) {
            remaining++;
        }
    }
    
    TEST_ASSERT(remaining == 0, "all keys should be deleted");
    
    kv_close(g_store);
    g_store = NULL;
    return 0;
}

/* 测试：压力测试 */
static int test_stress(void) {
    printf("\n--- test_stress ---\n");
    cleanup();
    
    kvstore_config_t config = {
        .cache_capacity = 100,
        .db_path = TEST_DB_FILE
    };
    
    g_store = kv_open(&config);
    TEST_ASSERT(g_store != NULL, "kv_open should succeed");
    
    pthread_t threads[NUM_THREADS];
    int ids[NUM_THREADS];
    
    for (int i = 0; i < NUM_THREADS; i++) {
        ids[i] = i;
        pthread_create(&threads[i], NULL, thread_stress, &ids[i]);
    }
    
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
    
    /* 如果没有崩溃就算成功 */
    TEST_ASSERT(1, "stress test completed without crash");
    
    kv_close(g_store);
    g_store = NULL;
    return 0;
}

int main(void) {
    printf("=== Mini LevelDB Thread Safety Tests ===\n");
    
    int failed = 0;
    
    if (test_concurrent_write() != 0) failed++;
    if (test_concurrent_read_write() != 0) failed++;
    if (test_mixed_operations() != 0) failed++;
    if (test_concurrent_delete() != 0) failed++;
    if (test_stress() != 0) failed++;
    
    cleanup();
    
    printf("\n=== Test Summary ===\n");
    printf("Tests run: %d\n", tests_run);
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_run - tests_passed);
    
    return failed > 0 ? 1 : 0;
}
