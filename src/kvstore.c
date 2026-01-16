/**
 * Mini LevelDB - Key-Value Store Implementation
 * 
 * 主API实现，协调LRU缓存和持久化存储
 * 使用pthread互斥锁保证线程安全
 */

#include "../include/kvstore.h"
#include "../include/error_codes.h"
#include "lru_cache.h"
#include "storage.h"
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <stdio.h>

/* 存储引擎内部结构 */
struct kvstore {
    lru_cache_t* cache;         /* LRU缓存 */
    storage_t* storage;         /* 持久化存储 */
    char* db_path;              /* 数据库文件路径 */
    pthread_mutex_t mutex;      /* 互斥锁 */
    int is_open;                /* 是否已打开 */
    int dirty;                  /* 是否有未刷盘数据 */
};

/* 内部函数：验证key有效性 */
static int validate_key(const char* key) {
    if (!key) {
        return KV_ERR_NULL_PARAM;
    }
    
    size_t len = strlen(key);
    if (len > KV_MAX_KEY_LEN) {
        return KV_ERR_KEY_TOO_LONG;
    }
    
    return KV_SUCCESS;
}

/* 内部函数：验证value有效性 */
static int validate_value(const char* value) {
    if (!value) {
        return KV_SUCCESS; /* value可以为NULL（表示空字符串） */
    }
    
    size_t len = strlen(value);
    if (len > KV_MAX_VALUE_LEN) {
        return KV_ERR_VALUE_TOO_LONG;
    }
    
    return KV_SUCCESS;
}

/* 从磁盘加载数据的回调函数 */
typedef struct {
    lru_cache_t* cache;
    size_t loaded;
} load_ctx_t;

static int load_callback(const char* key, const char* value, void* ctx) {
    load_ctx_t* lctx = (load_ctx_t*)ctx;
    
    /* 加载到缓存（可能触发淘汰，但初始加载时不需要保存淘汰数据） */
    evicted_entry_t evicted;
    lru_put(lctx->cache, key, value, &evicted);
    lru_free_evicted(&evicted);
    lctx->loaded++;
    
    return 0;
}

kvstore_t* kv_open(const kvstore_config_t* config) {
    kvstore_t* store = (kvstore_t*)malloc(sizeof(kvstore_t));
    if (!store) {
        return NULL;
    }
    
    memset(store, 0, sizeof(kvstore_t));
    
    /* 确定配置参数 */
    size_t cache_capacity = KV_DEFAULT_CACHE_SIZE;
    const char* db_path = KV_DEFAULT_DB_FILE;
    
    if (config) {
        if (config->cache_capacity > 0) {
            cache_capacity = config->cache_capacity;
        }
        if (config->db_path) {
            db_path = config->db_path;
        }
    }
    
    /* 复制数据库路径 */
    store->db_path = strdup(db_path);
    if (!store->db_path) {
        free(store);
        return NULL;
    }
    
    /* 创建LRU缓存 */
    store->cache = lru_create(cache_capacity);
    if (!store->cache) {
        free(store->db_path);
        free(store);
        return NULL;
    }
    
    /* 打开存储文件 */
    store->storage = storage_open(db_path);
    if (!store->storage) {
        lru_destroy(store->cache);
        free(store->db_path);
        free(store);
        return NULL;
    }
    
    /* 初始化互斥锁 */
    if (pthread_mutex_init(&store->mutex, NULL) != 0) {
        storage_close(store->storage);
        lru_destroy(store->cache);
        free(store->db_path);
        free(store);
        return NULL;
    }
    
    /* 从磁盘加载数据到缓存 */
    load_ctx_t lctx;
    lctx.cache = store->cache;
    lctx.loaded = 0;
    storage_foreach(store->storage, load_callback, &lctx);
    
    store->is_open = 1;
    store->dirty = 0;
    
    return store;
}

/* flush时合并磁盘和缓存数据的辅助结构 */
typedef struct {
    hash_table_t* merged;  /* 合并后的数据 */
} merge_ctx_t;

/* 从磁盘加载数据到合并表的回调 */
static int merge_disk_callback(const char* key, const char* value, void* ctx) {
    merge_ctx_t* mctx = (merge_ctx_t*)ctx;
    ht_put(mctx->merged, key, value);
    return 0;
}

/* 从缓存加载数据到合并表的回调（会覆盖磁盘数据） */
static int merge_cache_callback(const char* key, const char* value, void* ctx) {
    merge_ctx_t* mctx = (merge_ctx_t*)ctx;
    ht_put(mctx->merged, key, value);
    return 0;
}

/* 将合并后的数据写入文件的辅助函数 */
static int write_merged_data(hash_table_t* merged, FILE* fp, uint64_t* count) {
    *count = 0;
    for (size_t i = 0; i < merged->capacity; i++) {
        hash_node_t* node = merged->buckets[i];
        while (node) {
            size_t key_len = node->key ? strlen(node->key) : 0;
            size_t value_len = node->value ? strlen(node->value) : 0;
            
            record_header_t rec_header;
            rec_header.status = RECORD_STATUS_ACTIVE;
            rec_header.key_len = (uint16_t)key_len;
            rec_header.value_len = (uint16_t)value_len;
            
            if (fwrite(&rec_header, sizeof(record_header_t), 1, fp) != 1) return -1;
            if (key_len > 0 && fwrite(node->key, 1, key_len, fp) != key_len) return -1;
            if (value_len > 0 && fwrite(node->value, 1, value_len, fp) != value_len) return -1;
            
            (*count)++;
            node = node->next;
        }
    }
    return 0;
}

void kv_close(kvstore_t* store) {
    if (!store) {
        return;
    }
    
    pthread_mutex_lock(&store->mutex);
    
    /* 如果有未刷盘数据，先刷盘 */
    if (store->dirty && store->is_open && store->storage) {
        /* 直接调用内部刷盘逻辑（已持有锁） */
        const char* orig_path = storage_get_path(store->storage);
        if (orig_path) {
            char* path = strdup(orig_path);
            if (path) {
                /* 创建合并哈希表 */
                hash_table_t* merged = ht_create(2048);
                if (merged) {
                    /* 先从磁盘加载所有数据 */
                    merge_ctx_t mctx;
                    mctx.merged = merged;
                    storage_foreach(store->storage, merge_disk_callback, &mctx);
                    
                    /* 再用缓存数据覆盖 */
                    lru_foreach(store->cache, merge_cache_callback, &mctx);
                    
                    size_t path_len = strlen(path);
                    char* tmp_path = (char*)malloc(path_len + 5);
                    if (tmp_path) {
                        snprintf(tmp_path, path_len + 5, "%s.tmp", path);
                        
                        FILE* tmp_fp = fopen(tmp_path, "wb");
                        if (tmp_fp) {
                            /* 写入文件头 */
                            uint32_t magic = 0x44564C4D;
                            uint16_t version = 1;
                            uint16_t reserved1 = 0;
                            uint64_t record_count = 0;
                            uint64_t file_size = 0;
                            uint64_t timestamp = 0;
                            uint8_t reserved2[32] = {0};
                            
                            fwrite(&magic, sizeof(uint32_t), 1, tmp_fp);
                            fwrite(&version, sizeof(uint16_t), 1, tmp_fp);
                            fwrite(&reserved1, sizeof(uint16_t), 1, tmp_fp);
                            fwrite(&record_count, sizeof(uint64_t), 1, tmp_fp);
                            fwrite(&file_size, sizeof(uint64_t), 1, tmp_fp);
                            fwrite(&timestamp, sizeof(uint64_t), 1, tmp_fp);
                            fwrite(reserved2, 1, 32, tmp_fp);
                            
                            /* 写入合并后的所有数据 */
                            write_merged_data(merged, tmp_fp, &record_count);
                            
                            /* 更新文件头 */
                            file_size = (uint64_t)ftell(tmp_fp);
                            timestamp = (uint64_t)time(NULL);
                            
                            fseek(tmp_fp, 8, SEEK_SET);
                            fwrite(&record_count, sizeof(uint64_t), 1, tmp_fp);
                            fwrite(&file_size, sizeof(uint64_t), 1, tmp_fp);
                            fwrite(&timestamp, sizeof(uint64_t), 1, tmp_fp);
                            
                            fflush(tmp_fp);
                            fclose(tmp_fp);
                            
                            /* 关闭当前存储文件 */
                            storage_close(store->storage);
                            store->storage = NULL;
                            
                            /* 原子替换 */
                            rename(tmp_path, path);
                        }
                        
                        free(tmp_path);
                    }
                    ht_destroy(merged);
                }
                free(path);
            }
        }
    }
    
    store->is_open = 0;
    
    pthread_mutex_unlock(&store->mutex);
    
    /* 销毁资源 */
    pthread_mutex_destroy(&store->mutex);
    
    if (store->storage) {
        storage_close(store->storage);
    }
    lru_destroy(store->cache);
    free(store->db_path);
    free(store);
}

int kv_put(kvstore_t* store, const char* key, const char* value) {
    if (!store) {
        return KV_ERR_NULL_PARAM;
    }
    
    /* 验证参数 */
    int ret = validate_key(key);
    if (ret != KV_SUCCESS) {
        return ret;
    }
    
    ret = validate_value(value);
    if (ret != KV_SUCCESS) {
        return ret;
    }
    
    pthread_mutex_lock(&store->mutex);
    
    if (!store->is_open) {
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_NOT_OPEN;
    }
    
    /* 插入到缓存 */
    evicted_entry_t evicted;
    ret = lru_put(store->cache, key, value ? value : "", &evicted);
    
    if (ret == 0) {
        store->dirty = 1;
        
        /* 如果有被淘汰的数据，需要写入磁盘 */
        if (evicted.key) {
            storage_write_record(store->storage, evicted.key, evicted.value);
        }
        lru_free_evicted(&evicted);
    }
    
    pthread_mutex_unlock(&store->mutex);
    
    return ret == 0 ? KV_SUCCESS : KV_ERR_OUT_OF_MEMORY;
}

char* kv_get(kvstore_t* store, const char* key) {
    if (!store) {
        return NULL;
    }
    
    /* 验证参数 */
    if (validate_key(key) != KV_SUCCESS) {
        return NULL;
    }
    
    pthread_mutex_lock(&store->mutex);
    
    if (!store->is_open) {
        pthread_mutex_unlock(&store->mutex);
        return NULL;
    }
    
    /* 先从缓存查找 */
    const char* value = lru_get(store->cache, key);
    
    char* result = NULL;
    
    if (value) {
        /* 缓存命中，复制value */
        result = strdup(value);
    } else {
        /* 缓存未命中，从磁盘读取 */
        result = storage_read(store->storage, key);
        
        if (result) {
            /* 加载到缓存 */
            evicted_entry_t evicted;
            lru_put(store->cache, key, result, &evicted);
            
            /* 如果有被淘汰的数据，写入磁盘 */
            if (evicted.key) {
                storage_write_record(store->storage, evicted.key, evicted.value);
            }
            lru_free_evicted(&evicted);
        }
    }
    
    pthread_mutex_unlock(&store->mutex);
    
    return result;
}

int kv_delete(kvstore_t* store, const char* key) {
    if (!store) {
        return KV_ERR_NULL_PARAM;
    }
    
    /* 验证参数 */
    int ret = validate_key(key);
    if (ret != KV_SUCCESS) {
        return ret;
    }
    
    pthread_mutex_lock(&store->mutex);
    
    if (!store->is_open) {
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_NOT_OPEN;
    }
    
    /* 检查是否存在 */
    int exists = lru_exists(store->cache, key);
    
    if (!exists) {
        /* 缓存中不存在，检查磁盘 */
        char* disk_value = storage_read(store->storage, key);
        if (disk_value) {
            free(disk_value);
            exists = 1;
        }
    }
    
    if (!exists) {
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_NOT_FOUND;
    }
    
    /* 从缓存删除 */
    lru_delete(store->cache, key);
    
    /* 写入删除标记到磁盘 */
    storage_write_tombstone(store->storage, key);
    
    store->dirty = 1;
    
    pthread_mutex_unlock(&store->mutex);
    
    return KV_SUCCESS;
}

int kv_batch_operate(kvstore_t* store, operation_t* oper_list, int count) {
    if (!store || !oper_list) {
        return KV_ERR_NULL_PARAM;
    }
    
    if (count <= 0) {
        return KV_ERR_INVALID_OPERATION;
    }
    
    /* 预验证所有操作 */
    for (int i = 0; i < count; i++) {
        int ret = validate_key(oper_list[i].key);
        if (ret != KV_SUCCESS) {
            return ret;
        }
        
        if (oper_list[i].type == OP_PUT) {
            ret = validate_value(oper_list[i].value);
            if (ret != KV_SUCCESS) {
                return ret;
            }
        } else if (oper_list[i].type != OP_DELETE) {
            return KV_ERR_INVALID_OPERATION;
        }
    }
    
    pthread_mutex_lock(&store->mutex);
    
    if (!store->is_open) {
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_NOT_OPEN;
    }
    
    /* 执行所有操作 */
    int result = KV_SUCCESS;
    
    for (int i = 0; i < count; i++) {
        if (oper_list[i].type == OP_PUT) {
            evicted_entry_t evicted;
            int ret = lru_put(store->cache, oper_list[i].key,
                            oper_list[i].value ? oper_list[i].value : "", &evicted);
            
            if (ret != 0) {
                result = KV_ERR_OUT_OF_MEMORY;
                break;
            }
            
            if (evicted.key) {
                storage_write_record(store->storage, evicted.key, evicted.value);
            }
            lru_free_evicted(&evicted);
            
        } else { /* OP_DELETE */
            /* 从缓存删除 */
            lru_delete(store->cache, oper_list[i].key);
            /* 写入删除标记 */
            storage_write_tombstone(store->storage, oper_list[i].key);
        }
    }
    
    if (result == KV_SUCCESS) {
        store->dirty = 1;
    }
    
    pthread_mutex_unlock(&store->mutex);
    
    return result;
}

int kv_flush(kvstore_t* store) {
    if (!store) {
        return KV_ERR_NULL_PARAM;
    }
    
    pthread_mutex_lock(&store->mutex);
    
    if (!store->is_open) {
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_NOT_OPEN;
    }
    
    if (!store->dirty) {
        /* 没有需要刷盘的数据 */
        pthread_mutex_unlock(&store->mutex);
        return KV_SUCCESS;
    }
    
    /* 获取存储路径（复制一份，因为storage_close会释放原来的） */
    const char* orig_path = storage_get_path(store->storage);
    if (!orig_path) {
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_FILE_WRITE;
    }
    
    char* path = strdup(orig_path);
    if (!path) {
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_OUT_OF_MEMORY;
    }
    
    /* 创建合并哈希表（用于合并磁盘和缓存数据） */
    hash_table_t* merged = ht_create(2048);
    if (!merged) {
        free(path);
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_OUT_OF_MEMORY;
    }
    
    /* 先从磁盘加载所有数据 */
    merge_ctx_t mctx;
    mctx.merged = merged;
    storage_foreach(store->storage, merge_disk_callback, &mctx);
    
    /* 再用缓存数据覆盖（缓存数据更新） */
    lru_foreach(store->cache, merge_cache_callback, &mctx);
    
    /* 创建临时文件 */
    size_t path_len = strlen(path);
    char* tmp_path = (char*)malloc(path_len + 5);
    if (!tmp_path) {
        ht_destroy(merged);
        free(path);
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_OUT_OF_MEMORY;
    }
    snprintf(tmp_path, path_len + 5, "%s.tmp", path);
    
    FILE* tmp_fp = fopen(tmp_path, "wb");
    if (!tmp_fp) {
        free(tmp_path);
        ht_destroy(merged);
        free(path);
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_FILE_OPEN;
    }
    
    /* 写入文件头 */
    uint32_t magic = 0x44564C4D; /* STORAGE_MAGIC */
    uint16_t version = 1;
    uint16_t reserved1 = 0;
    uint64_t record_count = 0;
    uint64_t file_size = 0;
    uint64_t timestamp = 0;
    uint8_t reserved2[32] = {0};
    
    fwrite(&magic, sizeof(uint32_t), 1, tmp_fp);
    fwrite(&version, sizeof(uint16_t), 1, tmp_fp);
    fwrite(&reserved1, sizeof(uint16_t), 1, tmp_fp);
    fwrite(&record_count, sizeof(uint64_t), 1, tmp_fp);
    fwrite(&file_size, sizeof(uint64_t), 1, tmp_fp);
    fwrite(&timestamp, sizeof(uint64_t), 1, tmp_fp);
    fwrite(reserved2, 1, 32, tmp_fp);
    
    /* 写入合并后的所有数据 */
    write_merged_data(merged, tmp_fp, &record_count);
    
    /* 释放合并哈希表 */
    ht_destroy(merged);
    
    /* 更新文件头 */
    file_size = (uint64_t)ftell(tmp_fp);
    timestamp = (uint64_t)time(NULL);
    
    fseek(tmp_fp, 8, SEEK_SET);
    fwrite(&record_count, sizeof(uint64_t), 1, tmp_fp);
    fwrite(&file_size, sizeof(uint64_t), 1, tmp_fp);
    fwrite(&timestamp, sizeof(uint64_t), 1, tmp_fp);
    
    fflush(tmp_fp);
    
    /* 同步到磁盘 */
    int fd = fileno(tmp_fp);
    if (fd >= 0) {
        fsync(fd);
    }
    
    fclose(tmp_fp);
    
    /* 关闭当前存储 */
    storage_close(store->storage);
    store->storage = NULL;
    
    /* 原子替换 */
    if (rename(tmp_path, path) != 0) {
        /* 失败，尝试恢复 */
        store->storage = storage_open(path);
        free(tmp_path);
        free(path);
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_FILE_WRITE;
    }
    
    free(tmp_path);
    
    /* 重新打开存储 */
    store->storage = storage_open(path);
    free(path);
    
    if (!store->storage) {
        pthread_mutex_unlock(&store->mutex);
        return KV_ERR_FILE_OPEN;
    }
    
    store->dirty = 0;
    
    pthread_mutex_unlock(&store->mutex);
    
    return KV_SUCCESS;
}

int kv_size(kvstore_t* store) {
    if (!store) {
        return -1;
    }
    
    pthread_mutex_lock(&store->mutex);
    
    if (!store->is_open) {
        pthread_mutex_unlock(&store->mutex);
        return -1;
    }
    
    int size = (int)lru_size(store->cache);
    
    pthread_mutex_unlock(&store->mutex);
    
    return size;
}

int kv_exists(kvstore_t* store, const char* key) {
    if (!store || !key) {
        return -1;
    }
    
    if (validate_key(key) != KV_SUCCESS) {
        return -1;
    }
    
    pthread_mutex_lock(&store->mutex);
    
    if (!store->is_open) {
        pthread_mutex_unlock(&store->mutex);
        return -1;
    }
    
    int exists = lru_exists(store->cache, key);
    
    if (!exists && store->storage) {
        /* 检查磁盘 */
        char* value = storage_read(store->storage, key);
        if (value) {
            free(value);
            exists = 1;
        }
    }
    
    pthread_mutex_unlock(&store->mutex);
    
    return exists;
}
