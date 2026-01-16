/**
 * Mini LevelDB - LRU Cache Internal Header
 * 
 * 基于双向链表 + 哈希表的 LRU 缓存实现
 */

#ifndef MINI_LEVELDB_LRU_CACHE_H
#define MINI_LEVELDB_LRU_CACHE_H

#include <stddef.h>
#include "hash_table.h"

/* LRU链表节点 */
typedef struct lru_node {
    char* key;                      /* 键（冗余存储，方便淘汰时使用） */
    hash_node_t* hash_node;         /* 关联的哈希表节点 */
    struct lru_node* prev;          /* 前驱节点 */
    struct lru_node* next;          /* 后继节点 */
} lru_node_t;

/* LRU缓存结构 */
typedef struct lru_cache {
    lru_node_t* head;               /* 虚拟头节点（最近使用） */
    lru_node_t* tail;               /* 虚拟尾节点（最久未使用） */
    hash_table_t* ht;               /* 哈希表用于快速查找 */
    size_t capacity;                /* 缓存容量 */
    size_t size;                    /* 当前缓存条目数 */
} lru_cache_t;

/* 被淘汰的条目信息 */
typedef struct {
    char* key;
    char* value;
} evicted_entry_t;

/**
 * 创建LRU缓存
 * @param capacity 缓存容量
 * @return 成功返回缓存指针，失败返回NULL
 */
lru_cache_t* lru_create(size_t capacity);

/**
 * 销毁LRU缓存
 * @param cache 缓存指针
 */
void lru_destroy(lru_cache_t* cache);

/**
 * 插入或更新键值对
 * 如果缓存已满，会淘汰最久未访问的条目
 * 
 * @param cache   缓存指针
 * @param key     键
 * @param value   值
 * @param evicted 输出参数，存放被淘汰的条目（如果有）
 * @return 成功返回0，失败返回-1
 */
int lru_put(lru_cache_t* cache, const char* key, const char* value, 
            evicted_entry_t* evicted);

/**
 * 查询键值
 * 命中时会将该条目移到链表头部
 * 
 * @param cache 缓存指针
 * @param key   键
 * @return 找到返回value指针（不要释放），未找到返回NULL
 */
const char* lru_get(lru_cache_t* cache, const char* key);

/**
 * 删除指定键
 * @param cache 缓存指针
 * @param key   键
 * @return 成功返回0，未找到返回-1
 */
int lru_delete(lru_cache_t* cache, const char* key);

/**
 * 检查键是否存在
 * @param cache 缓存指针
 * @param key   键
 * @return 存在返回1，不存在返回0
 */
int lru_exists(lru_cache_t* cache, const char* key);

/**
 * 获取缓存当前大小
 * @param cache 缓存指针
 * @return 当前条目数
 */
size_t lru_size(lru_cache_t* cache);

/**
 * 遍历缓存中所有条目的回调函数类型
 * @param key   键
 * @param value 值
 * @param ctx   用户上下文
 * @return 返回0继续遍历，非0停止遍历
 */
typedef int (*lru_foreach_callback)(const char* key, const char* value, void* ctx);

/**
 * 遍历缓存中所有条目
 * @param cache    缓存指针
 * @param callback 回调函数
 * @param ctx      用户上下文
 */
void lru_foreach(lru_cache_t* cache, lru_foreach_callback callback, void* ctx);

/**
 * 释放被淘汰条目的内存
 * @param evicted 被淘汰的条目
 */
void lru_free_evicted(evicted_entry_t* evicted);

#endif /* MINI_LEVELDB_LRU_CACHE_H */
