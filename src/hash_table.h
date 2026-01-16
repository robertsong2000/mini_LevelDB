/**
 * Mini LevelDB - Hash Table Internal Header
 * 
 * 基于链地址法的哈希表实现，用于快速键查找
 */

#ifndef MINI_LEVELDB_HASH_TABLE_H
#define MINI_LEVELDB_HASH_TABLE_H

#include <stddef.h>

/* 前向声明 */
struct lru_node;

/* 哈希表节点 */
typedef struct hash_node {
    char* key;                      /* 键（动态分配） */
    char* value;                    /* 值（动态分配） */
    struct hash_node* next;         /* 冲突链表下一个节点 */
    struct lru_node* lru_node;      /* 关联的LRU节点 */
} hash_node_t;

/* 哈希表结构 */
typedef struct hash_table {
    hash_node_t** buckets;          /* 桶数组 */
    size_t capacity;                /* 桶数量 */
    size_t size;                    /* 当前存储条目数 */
} hash_table_t;

/**
 * 创建哈希表
 * @param capacity 初始桶数量
 * @return 成功返回哈希表指针，失败返回NULL
 */
hash_table_t* ht_create(size_t capacity);

/**
 * 销毁哈希表
 * @param ht 哈希表指针
 */
void ht_destroy(hash_table_t* ht);

/**
 * 插入或更新键值对
 * @param ht    哈希表指针
 * @param key   键
 * @param value 值
 * @return 成功返回新建/更新的节点指针，失败返回NULL
 */
hash_node_t* ht_put(hash_table_t* ht, const char* key, const char* value);

/**
 * 查询键
 * @param ht  哈希表指针
 * @param key 键
 * @return 找到返回节点指针，未找到返回NULL
 */
hash_node_t* ht_get(hash_table_t* ht, const char* key);

/**
 * 删除键
 * @param ht  哈希表指针
 * @param key 键
 * @return 成功返回0，未找到返回-1
 */
int ht_delete(hash_table_t* ht, const char* key);

/**
 * 从哈希表中移除节点（不释放节点内存）
 * @param ht   哈希表指针
 * @param node 要移除的节点
 * @return 成功返回0，失败返回-1
 */
int ht_remove_node(hash_table_t* ht, hash_node_t* node);

/**
 * 计算字符串的哈希值
 * @param key 字符串
 * @return 哈希值
 */
unsigned long ht_hash(const char* key);

#endif /* MINI_LEVELDB_HASH_TABLE_H */
