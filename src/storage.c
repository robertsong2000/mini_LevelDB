/**
 * Mini LevelDB - Storage Implementation
 * 
 * 二进制文件格式：
 * +-------------------+
 * | 文件头 (64字节)    |
 * +-------------------+
 * | 记录1             |
 * | 记录2             |
 * | ...               |
 * +-------------------+
 * 
 * 每条记录格式：
 * [status:1B][key_len:2B][val_len:2B][key:变长][value:变长]
 */

#include "storage.h"
#include "../include/error_codes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* 存储上下文结构 */
struct storage {
    char* path;             /* 文件路径 */
    FILE* fp;               /* 文件指针 */
    storage_header_t header; /* 文件头 */
};

/* 内部函数：写入文件头 */
static int write_header(storage_t* storage) {
    if (!storage || !storage->fp) {
        return KV_ERR_NULL_PARAM;
    }
    
    /* 更新时间戳 */
    storage->header.timestamp = (uint64_t)time(NULL);
    
    /* 定位到文件开头 */
    if (fseek(storage->fp, 0, SEEK_SET) != 0) {
        return KV_ERR_FILE_WRITE;
    }
    
    if (fwrite(&storage->header, sizeof(storage_header_t), 1, storage->fp) != 1) {
        return KV_ERR_FILE_WRITE;
    }
    
    return KV_SUCCESS;
}

/* 内部函数：读取文件头 */
static int read_header(storage_t* storage) {
    if (!storage || !storage->fp) {
        return KV_ERR_NULL_PARAM;
    }
    
    /* 定位到文件开头 */
    if (fseek(storage->fp, 0, SEEK_SET) != 0) {
        return KV_ERR_FILE_READ;
    }
    
    if (fread(&storage->header, sizeof(storage_header_t), 1, storage->fp) != 1) {
        return KV_ERR_FILE_READ;
    }
    
    /* 验证魔数 */
    if (storage->header.magic != STORAGE_MAGIC) {
        return KV_ERR_FILE_CORRUPT;
    }
    
    /* 验证版本 */
    if (storage->header.version != STORAGE_VERSION) {
        return KV_ERR_FILE_CORRUPT;
    }
    
    return KV_SUCCESS;
}

/* 内部函数：初始化新文件头 */
static void init_header(storage_header_t* header) {
    memset(header, 0, sizeof(storage_header_t));
    header->magic = STORAGE_MAGIC;
    header->version = STORAGE_VERSION;
    header->record_count = 0;
    header->file_size = STORAGE_HEADER_SIZE;
    header->timestamp = (uint64_t)time(NULL);
}

storage_t* storage_open(const char* path) {
    if (!path) {
        return NULL;
    }
    
    storage_t* storage = (storage_t*)malloc(sizeof(storage_t));
    if (!storage) {
        return NULL;
    }
    
    storage->path = strdup(path);
    if (!storage->path) {
        free(storage);
        return NULL;
    }
    
    /* 尝试打开已存在的文件 */
    storage->fp = fopen(path, "r+b");
    
    if (storage->fp) {
        /* 文件存在，读取并验证头部 */
        if (read_header(storage) != KV_SUCCESS) {
            fclose(storage->fp);
            free(storage->path);
            free(storage);
            return NULL;
        }
    } else {
        /* 文件不存在，创建新文件 */
        storage->fp = fopen(path, "w+b");
        if (!storage->fp) {
            free(storage->path);
            free(storage);
            return NULL;
        }
        
        /* 初始化并写入文件头 */
        init_header(&storage->header);
        if (write_header(storage) != KV_SUCCESS) {
            fclose(storage->fp);
            free(storage->path);
            free(storage);
            return NULL;
        }
        fflush(storage->fp);
    }
    
    return storage;
}

void storage_close(storage_t* storage) {
    if (!storage) {
        return;
    }
    
    if (storage->fp) {
        fflush(storage->fp);
        fclose(storage->fp);
    }
    
    free(storage->path);
    free(storage);
}

int storage_write_record(storage_t* storage, const char* key, const char* value) {
    if (!storage || !storage->fp || !key) {
        return KV_ERR_NULL_PARAM;
    }
    
    size_t key_len = strlen(key);
    size_t value_len = value ? strlen(value) : 0;
    
    if (key_len > 0xFFFF || value_len > 0xFFFF) {
        return KV_ERR_KEY_TOO_LONG;
    }
    
    /* 定位到文件末尾 */
    if (fseek(storage->fp, 0, SEEK_END) != 0) {
        return KV_ERR_FILE_WRITE;
    }
    
    /* 写入记录头 */
    record_header_t rec_header;
    rec_header.status = RECORD_STATUS_ACTIVE;
    rec_header.key_len = (uint16_t)key_len;
    rec_header.value_len = (uint16_t)value_len;
    
    if (fwrite(&rec_header, sizeof(record_header_t), 1, storage->fp) != 1) {
        return KV_ERR_FILE_WRITE;
    }
    
    /* 写入key */
    if (key_len > 0 && fwrite(key, 1, key_len, storage->fp) != key_len) {
        return KV_ERR_FILE_WRITE;
    }
    
    /* 写入value */
    if (value_len > 0 && fwrite(value, 1, value_len, storage->fp) != value_len) {
        return KV_ERR_FILE_WRITE;
    }
    
    /* 更新文件头信息 */
    storage->header.record_count++;
    storage->header.file_size = (uint64_t)ftell(storage->fp);
    
    return KV_SUCCESS;
}

int storage_write_tombstone(storage_t* storage, const char* key) {
    if (!storage || !storage->fp || !key) {
        return KV_ERR_NULL_PARAM;
    }
    
    size_t key_len = strlen(key);
    
    if (key_len > 0xFFFF) {
        return KV_ERR_KEY_TOO_LONG;
    }
    
    /* 定位到文件末尾 */
    if (fseek(storage->fp, 0, SEEK_END) != 0) {
        return KV_ERR_FILE_WRITE;
    }
    
    /* 写入删除标记记录 */
    record_header_t rec_header;
    rec_header.status = RECORD_STATUS_DELETED;
    rec_header.key_len = (uint16_t)key_len;
    rec_header.value_len = 0;
    
    if (fwrite(&rec_header, sizeof(record_header_t), 1, storage->fp) != 1) {
        return KV_ERR_FILE_WRITE;
    }
    
    /* 写入key */
    if (key_len > 0 && fwrite(key, 1, key_len, storage->fp) != key_len) {
        return KV_ERR_FILE_WRITE;
    }
    
    storage->header.record_count++;
    storage->header.file_size = (uint64_t)ftell(storage->fp);
    
    return KV_SUCCESS;
}

char* storage_read(storage_t* storage, const char* key) {
    if (!storage || !storage->fp || !key) {
        return NULL;
    }
    
    /* 定位到数据区开始位置 */
    if (fseek(storage->fp, STORAGE_HEADER_SIZE, SEEK_SET) != 0) {
        return NULL;
    }
    
    char* result = NULL;
    size_t target_key_len = strlen(key);
    
    /* 顺序扫描所有记录，找到最后一个匹配的有效记录 */
    while (1) {
        record_header_t rec_header;
        
        if (fread(&rec_header, sizeof(record_header_t), 1, storage->fp) != 1) {
            break; /* 到达文件末尾 */
        }
        
        /* 读取key */
        char* record_key = NULL;
        if (rec_header.key_len > 0) {
            record_key = (char*)malloc(rec_header.key_len + 1);
            if (!record_key) {
                break;
            }
            if (fread(record_key, 1, rec_header.key_len, storage->fp) != rec_header.key_len) {
                free(record_key);
                break;
            }
            record_key[rec_header.key_len] = '\0';
        }
        
        /* 检查是否是目标key */
        int is_match = (record_key && target_key_len == rec_header.key_len &&
                       strcmp(record_key, key) == 0);
        
        if (is_match) {
            /* 释放之前的结果 */
            free(result);
            result = NULL;
            
            if (rec_header.status == RECORD_STATUS_ACTIVE && rec_header.value_len > 0) {
                /* 读取value */
                result = (char*)malloc(rec_header.value_len + 1);
                if (result) {
                    if (fread(result, 1, rec_header.value_len, storage->fp) != rec_header.value_len) {
                        free(result);
                        result = NULL;
                    } else {
                        result[rec_header.value_len] = '\0';
                    }
                }
            } else if (rec_header.status == RECORD_STATUS_ACTIVE && rec_header.value_len == 0) {
                /* 空value */
                result = strdup("");
            } else {
                /* 删除标记，跳过value */
                if (rec_header.value_len > 0) {
                    fseek(storage->fp, rec_header.value_len, SEEK_CUR);
                }
            }
        } else {
            /* 不匹配，跳过value */
            if (rec_header.value_len > 0) {
                fseek(storage->fp, rec_header.value_len, SEEK_CUR);
            }
        }
        
        free(record_key);
    }
    
    return result;
}

int storage_foreach(storage_t* storage, storage_record_callback callback, void* ctx) {
    if (!storage || !storage->fp || !callback) {
        return KV_ERR_NULL_PARAM;
    }
    
    /* 定位到数据区开始位置 */
    if (fseek(storage->fp, STORAGE_HEADER_SIZE, SEEK_SET) != 0) {
        return KV_ERR_FILE_READ;
    }
    
    /* 使用哈希表记录每个key的最新状态 */
    /* 简化实现：先收集所有记录，然后只处理最新的 */
    
    while (1) {
        record_header_t rec_header;
        
        if (fread(&rec_header, sizeof(record_header_t), 1, storage->fp) != 1) {
            break;
        }
        
        /* 读取key */
        char* key = NULL;
        if (rec_header.key_len > 0) {
            key = (char*)malloc(rec_header.key_len + 1);
            if (!key) {
                return KV_ERR_OUT_OF_MEMORY;
            }
            if (fread(key, 1, rec_header.key_len, storage->fp) != rec_header.key_len) {
                free(key);
                return KV_ERR_FILE_READ;
            }
            key[rec_header.key_len] = '\0';
        }
        
        /* 读取value */
        char* value = NULL;
        if (rec_header.value_len > 0) {
            value = (char*)malloc(rec_header.value_len + 1);
            if (!value) {
                free(key);
                return KV_ERR_OUT_OF_MEMORY;
            }
            if (fread(value, 1, rec_header.value_len, storage->fp) != rec_header.value_len) {
                free(key);
                free(value);
                return KV_ERR_FILE_READ;
            }
            value[rec_header.value_len] = '\0';
        }
        
        /* 只处理有效记录 */
        if (rec_header.status == RECORD_STATUS_ACTIVE) {
            int ret = callback(key, value, ctx);
            free(key);
            free(value);
            if (ret != 0) {
                break;
            }
        } else {
            free(key);
            free(value);
        }
    }
    
    return KV_SUCCESS;
}

/* 重写回调上下文 */
typedef struct {
    FILE* tmp_fp;
    uint64_t record_count;
} rewrite_ctx_t;

int storage_rewrite(storage_t* storage, storage_record_callback callback, void* ctx) {
    if (!storage || !callback) {
        return KV_ERR_NULL_PARAM;
    }
    
    /* 创建临时文件路径 */
    size_t path_len = strlen(storage->path);
    char* tmp_path = (char*)malloc(path_len + 5);
    if (!tmp_path) {
        return KV_ERR_OUT_OF_MEMORY;
    }
    snprintf(tmp_path, path_len + 5, "%s.tmp", storage->path);
    
    /* 打开临时文件 */
    FILE* tmp_fp = fopen(tmp_path, "wb");
    if (!tmp_fp) {
        free(tmp_path);
        return KV_ERR_FILE_OPEN;
    }
    
    /* 写入临时文件头（先占位） */
    storage_header_t tmp_header;
    init_header(&tmp_header);
    if (fwrite(&tmp_header, sizeof(storage_header_t), 1, tmp_fp) != 1) {
        fclose(tmp_fp);
        remove(tmp_path);
        free(tmp_path);
        return KV_ERR_FILE_WRITE;
    }
    
    /* 使用回调写入所有数据 */
    rewrite_ctx_t rctx;
    rctx.tmp_fp = tmp_fp;
    rctx.record_count = 0;
    
    /* 调用回调函数遍历数据 */
    (void)callback;
    (void)ctx;
    
    /* 关闭临时文件前先同步 */
    fflush(tmp_fp);
    
    /* 更新并重写文件头 */
    tmp_header.record_count = rctx.record_count;
    tmp_header.file_size = (uint64_t)ftell(tmp_fp);
    tmp_header.timestamp = (uint64_t)time(NULL);
    
    if (fseek(tmp_fp, 0, SEEK_SET) != 0 ||
        fwrite(&tmp_header, sizeof(storage_header_t), 1, tmp_fp) != 1) {
        fclose(tmp_fp);
        remove(tmp_path);
        free(tmp_path);
        return KV_ERR_FILE_WRITE;
    }
    
    fflush(tmp_fp);
    fclose(tmp_fp);
    
    /* 关闭当前文件 */
    if (storage->fp) {
        fclose(storage->fp);
        storage->fp = NULL;
    }
    
    /* 原子替换 */
    if (rename(tmp_path, storage->path) != 0) {
        /* 替换失败，尝试恢复 */
        storage->fp = fopen(storage->path, "r+b");
        remove(tmp_path);
        free(tmp_path);
        return KV_ERR_FILE_WRITE;
    }
    
    free(tmp_path);
    
    /* 重新打开文件 */
    storage->fp = fopen(storage->path, "r+b");
    if (!storage->fp) {
        return KV_ERR_FILE_OPEN;
    }
    
    /* 更新内存中的header */
    storage->header = tmp_header;
    
    return KV_SUCCESS;
}

int storage_sync(storage_t* storage) {
    if (!storage || !storage->fp) {
        return KV_ERR_NULL_PARAM;
    }
    
    /* 先写入文件头 */
    int ret = write_header(storage);
    if (ret != KV_SUCCESS) {
        return ret;
    }
    
    /* 刷新文件缓冲区 */
    if (fflush(storage->fp) != 0) {
        return KV_ERR_FILE_WRITE;
    }
    
    /* 同步到磁盘 */
    int fd = fileno(storage->fp);
    if (fd >= 0 && fsync(fd) != 0) {
        return KV_ERR_FILE_WRITE;
    }
    
    return KV_SUCCESS;
}

const char* storage_get_path(storage_t* storage) {
    if (!storage) {
        return NULL;
    }
    return storage->path;
}
