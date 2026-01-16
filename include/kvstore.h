/**
 * Mini LevelDB - Key-Value Store API
 * 
 * 高性能可持久化键值存储引擎
 * 支持 LRU 缓存、线程安全、手动刷盘
 */

#ifndef MINI_LEVELDB_KVSTORE_H
#define MINI_LEVELDB_KVSTORE_H

#include <stddef.h>
#include "error_codes.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============== 常量定义 ============== */

#define KV_MAX_KEY_LEN      1024    /* key最大长度（字节） */
#define KV_MAX_VALUE_LEN    1024    /* value最大长度（字节） */
#define KV_DEFAULT_CACHE_SIZE 1024  /* 默认缓存条目数 */
#define KV_DEFAULT_DB_FILE  "kvstore.db"  /* 默认数据库文件名 */

/* ============== 类型定义 ============== */

/* 存储引擎句柄（不透明指针） */
typedef struct kvstore kvstore_t;

/* 批量操作类型 */
typedef enum {
    OP_PUT = 0,     /* 插入或更新 */
    OP_DELETE = 1   /* 删除 */
} operation_type_t;

/* 批量操作结构 */
typedef struct {
    operation_type_t type;  /* 操作类型 */
    const char* key;        /* 键 */
    const char* value;      /* 值（DELETE操作时可为NULL） */
} operation_t;

/* 配置选项 */
typedef struct {
    size_t cache_capacity;  /* 缓存容量，默认1024 */
    const char* db_path;    /* 数据库文件路径，默认"kvstore.db" */
} kvstore_config_t;

/* ============== 生命周期管理 ============== */

/**
 * 创建并打开键值存储引擎
 * 
 * @param config 配置选项，传NULL使用默认配置
 * @return 成功返回存储引擎句柄，失败返回NULL
 */
kvstore_t* kv_open(const kvstore_config_t* config);

/**
 * 关闭并销毁键值存储引擎
 * 自动将未刷盘的数据持久化到磁盘
 * 
 * @param store 存储引擎句柄
 */
void kv_close(kvstore_t* store);

/* ============== 核心 CRUD 操作 ============== */

/**
 * 插入或更新键值对
 * 
 * @param store 存储引擎句柄
 * @param key   键（UTF-8字符串，最大1024字节）
 * @param value 值（UTF-8字符串，最大1024字节）
 * @return 成功返回0，失败返回负数错误码
 */
int kv_put(kvstore_t* store, const char* key, const char* value);

/**
 * 根据键查询值
 * 
 * @param store 存储引擎句柄
 * @param key   键（UTF-8字符串）
 * @return 成功返回值的副本（调用者负责free释放），不存在或失败返回NULL
 */
char* kv_get(kvstore_t* store, const char* key);

/**
 * 删除指定键
 * 
 * @param store 存储引擎句柄
 * @param key   键（UTF-8字符串）
 * @return 成功返回0，key不存在返回KV_ERR_NOT_FOUND，其他失败返回负数错误码
 */
int kv_delete(kvstore_t* store, const char* key);

/**
 * 批量执行多个操作
 * 
 * @param store     存储引擎句柄
 * @param oper_list 操作列表
 * @param count     操作数量
 * @return 成功返回0，失败返回负数错误码
 */
int kv_batch_operate(kvstore_t* store, operation_t* oper_list, int count);

/* ============== 持久化操作 ============== */

/**
 * 手动将内存数据刷新到磁盘
 * 
 * @param store 存储引擎句柄
 * @return 成功返回0，失败返回负数错误码
 */
int kv_flush(kvstore_t* store);

/* ============== 辅助函数 ============== */

/**
 * 获取当前缓存中的条目数量
 * 
 * @param store 存储引擎句柄
 * @return 缓存条目数量，失败返回-1
 */
int kv_size(kvstore_t* store);

/**
 * 检查指定key是否存在
 * 
 * @param store 存储引擎句柄
 * @param key   键
 * @return 存在返回1，不存在返回0，错误返回负数
 */
int kv_exists(kvstore_t* store, const char* key);

#ifdef __cplusplus
}
#endif

#endif /* MINI_LEVELDB_KVSTORE_H */
