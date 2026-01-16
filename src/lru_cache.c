/**
 * Mini LevelDB - LRU Cache Implementation
 * 
 * 使用双向链表维护访问顺序，哈希表提供O(1)查找
 * - 最近访问的节点在链表头部
 * - 最久未访问的节点在链表尾部
 * - 淘汰时从尾部移除
 */

#include "lru_cache.h"
#include <stdlib.h>
#include <string.h>

/* 内部函数：创建LRU节点 */
static lru_node_t* lru_node_create(const char* key, hash_node_t* hash_node) {
    lru_node_t* node = (lru_node_t*)malloc(sizeof(lru_node_t));
    if (!node) {
        return NULL;
    }
    
    node->key = strdup(key);
    if (!node->key) {
        free(node);
        return NULL;
    }
    
    node->hash_node = hash_node;
    node->prev = NULL;
    node->next = NULL;
    
    return node;
}

/* 内部函数：释放LRU节点 */
static void lru_node_destroy(lru_node_t* node) {
    if (node) {
        free(node->key);
        free(node);
    }
}

/* 内部函数：将节点添加到链表头部（head之后） */
static void lru_add_to_head(lru_cache_t* cache, lru_node_t* node) {
    node->prev = cache->head;
    node->next = cache->head->next;
    cache->head->next->prev = node;
    cache->head->next = node;
}

/* 内部函数：从链表中移除节点 */
static void lru_remove_node(lru_node_t* node) {
    node->prev->next = node->next;
    node->next->prev = node->prev;
}

/* 内部函数：将节点移动到链表头部 */
static void lru_move_to_head(lru_cache_t* cache, lru_node_t* node) {
    lru_remove_node(node);
    lru_add_to_head(cache, node);
}

/* 内部函数：移除链表尾部节点并返回 */
static lru_node_t* lru_remove_tail(lru_cache_t* cache) {
    lru_node_t* node = cache->tail->prev;
    if (node == cache->head) {
        return NULL; /* 链表为空 */
    }
    lru_remove_node(node);
    return node;
}

lru_cache_t* lru_create(size_t capacity) {
    if (capacity == 0) {
        capacity = 1024; /* 默认容量 */
    }
    
    lru_cache_t* cache = (lru_cache_t*)malloc(sizeof(lru_cache_t));
    if (!cache) {
        return NULL;
    }
    
    /* 创建哈希表，容量设为LRU容量的2倍以减少冲突 */
    cache->ht = ht_create(capacity * 2);
    if (!cache->ht) {
        free(cache);
        return NULL;
    }
    
    /* 创建虚拟头节点 */
    cache->head = (lru_node_t*)malloc(sizeof(lru_node_t));
    if (!cache->head) {
        ht_destroy(cache->ht);
        free(cache);
        return NULL;
    }
    
    /* 创建虚拟尾节点 */
    cache->tail = (lru_node_t*)malloc(sizeof(lru_node_t));
    if (!cache->tail) {
        free(cache->head);
        ht_destroy(cache->ht);
        free(cache);
        return NULL;
    }
    
    /* 初始化虚拟节点 */
    cache->head->key = NULL;
    cache->head->hash_node = NULL;
    cache->head->prev = NULL;
    cache->head->next = cache->tail;
    
    cache->tail->key = NULL;
    cache->tail->hash_node = NULL;
    cache->tail->prev = cache->head;
    cache->tail->next = NULL;
    
    cache->capacity = capacity;
    cache->size = 0;
    
    return cache;
}

void lru_destroy(lru_cache_t* cache) {
    if (!cache) {
        return;
    }
    
    /* 释放所有LRU节点（不包括虚拟头尾节点） */
    lru_node_t* node = cache->head->next;
    while (node != cache->tail) {
        lru_node_t* next = node->next;
        lru_node_destroy(node);
        node = next;
    }
    
    /* 释放虚拟头尾节点 */
    free(cache->head);
    free(cache->tail);
    
    /* 销毁哈希表 */
    ht_destroy(cache->ht);
    
    free(cache);
}

int lru_put(lru_cache_t* cache, const char* key, const char* value,
            evicted_entry_t* evicted) {
    if (!cache || !key) {
        return -1;
    }
    
    /* 初始化evicted */
    if (evicted) {
        evicted->key = NULL;
        evicted->value = NULL;
    }
    
    /* 查找是否已存在 */
    hash_node_t* hash_node = ht_get(cache->ht, key);
    
    if (hash_node) {
        /* 已存在，更新value并移到头部 */
        char* new_value = NULL;
        if (value) {
            new_value = strdup(value);
            if (!new_value) {
                return -1;
            }
        }
        free(hash_node->value);
        hash_node->value = new_value;
        
        /* 移动LRU节点到头部 */
        if (hash_node->lru_node) {
            lru_move_to_head(cache, hash_node->lru_node);
        }
        
        return 0;
    }
    
    /* 不存在，检查是否需要淘汰 */
    if (cache->size >= cache->capacity) {
        /* 淘汰最久未使用的节点 */
        lru_node_t* victim = lru_remove_tail(cache);
        if (victim) {
            /* 保存被淘汰的数据 */
            if (evicted) {
                evicted->key = strdup(victim->key);
                if (victim->hash_node && victim->hash_node->value) {
                    evicted->value = strdup(victim->hash_node->value);
                }
            }
            
            /* 从哈希表中移除 */
            if (victim->hash_node) {
                ht_remove_node(cache->ht, victim->hash_node);
                free(victim->hash_node->key);
                free(victim->hash_node->value);
                free(victim->hash_node);
            }
            
            lru_node_destroy(victim);
            cache->size--;
        }
    }
    
    /* 插入新节点到哈希表 */
    hash_node = ht_put(cache->ht, key, value);
    if (!hash_node) {
        return -1;
    }
    
    /* 创建LRU节点 */
    lru_node_t* lru_node = lru_node_create(key, hash_node);
    if (!lru_node) {
        ht_delete(cache->ht, key);
        return -1;
    }
    
    /* 建立双向关联 */
    hash_node->lru_node = lru_node;
    
    /* 添加到链表头部 */
    lru_add_to_head(cache, lru_node);
    cache->size++;
    
    return 0;
}

const char* lru_get(lru_cache_t* cache, const char* key) {
    if (!cache || !key) {
        return NULL;
    }
    
    hash_node_t* hash_node = ht_get(cache->ht, key);
    if (!hash_node) {
        return NULL;
    }
    
    /* 移动到链表头部 */
    if (hash_node->lru_node) {
        lru_move_to_head(cache, hash_node->lru_node);
    }
    
    return hash_node->value;
}

int lru_delete(lru_cache_t* cache, const char* key) {
    if (!cache || !key) {
        return -1;
    }
    
    hash_node_t* hash_node = ht_get(cache->ht, key);
    if (!hash_node) {
        return -1;
    }
    
    /* 从LRU链表中移除 */
    lru_node_t* lru_node = hash_node->lru_node;
    if (lru_node) {
        lru_remove_node(lru_node);
        lru_node_destroy(lru_node);
    }
    
    /* 从哈希表中删除 */
    ht_delete(cache->ht, key);
    cache->size--;
    
    return 0;
}

int lru_exists(lru_cache_t* cache, const char* key) {
    if (!cache || !key) {
        return 0;
    }
    
    return ht_get(cache->ht, key) != NULL ? 1 : 0;
}

size_t lru_size(lru_cache_t* cache) {
    if (!cache) {
        return 0;
    }
    return cache->size;
}

void lru_foreach(lru_cache_t* cache, lru_foreach_callback callback, void* ctx) {
    if (!cache || !callback) {
        return;
    }
    
    /* 从头到尾遍历（最近访问到最久未访问） */
    lru_node_t* node = cache->head->next;
    while (node != cache->tail) {
        if (node->hash_node) {
            if (callback(node->key, node->hash_node->value, ctx) != 0) {
                break;
            }
        }
        node = node->next;
    }
}

void lru_free_evicted(evicted_entry_t* evicted) {
    if (evicted) {
        free(evicted->key);
        free(evicted->value);
        evicted->key = NULL;
        evicted->value = NULL;
    }
}
