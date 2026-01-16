/**
 * Mini LevelDB - Hash Table Implementation
 * 
 * 基于链地址法的哈希表实现
 * 使用 DJB2 哈希算法
 */

#include "hash_table.h"
#include <stdlib.h>
#include <string.h>

/* DJB2 哈希算法 */
unsigned long ht_hash(const char* key) {
    unsigned long hash = 5381;
    int c;
    
    while ((c = (unsigned char)*key++)) {
        hash = ((hash << 5) + hash) + c; /* hash * 33 + c */
    }
    
    return hash;
}

hash_table_t* ht_create(size_t capacity) {
    if (capacity == 0) {
        capacity = 1031; /* 默认使用质数作为桶数量 */
    }
    
    hash_table_t* ht = (hash_table_t*)malloc(sizeof(hash_table_t));
    if (!ht) {
        return NULL;
    }
    
    ht->buckets = (hash_node_t**)calloc(capacity, sizeof(hash_node_t*));
    if (!ht->buckets) {
        free(ht);
        return NULL;
    }
    
    ht->capacity = capacity;
    ht->size = 0;
    
    return ht;
}

void ht_destroy(hash_table_t* ht) {
    if (!ht) {
        return;
    }
    
    /* 释放所有节点 */
    for (size_t i = 0; i < ht->capacity; i++) {
        hash_node_t* node = ht->buckets[i];
        while (node) {
            hash_node_t* next = node->next;
            free(node->key);
            free(node->value);
            free(node);
            node = next;
        }
    }
    
    free(ht->buckets);
    free(ht);
}

hash_node_t* ht_put(hash_table_t* ht, const char* key, const char* value) {
    if (!ht || !key) {
        return NULL;
    }
    
    unsigned long hash = ht_hash(key);
    size_t index = hash % ht->capacity;
    
    /* 检查是否已存在，存在则更新 */
    hash_node_t* node = ht->buckets[index];
    while (node) {
        if (strcmp(node->key, key) == 0) {
            /* 更新value */
            char* new_value = NULL;
            if (value) {
                new_value = strdup(value);
                if (!new_value) {
                    return NULL;
                }
            }
            free(node->value);
            node->value = new_value;
            return node;
        }
        node = node->next;
    }
    
    /* 不存在，创建新节点 */
    hash_node_t* new_node = (hash_node_t*)malloc(sizeof(hash_node_t));
    if (!new_node) {
        return NULL;
    }
    
    new_node->key = strdup(key);
    if (!new_node->key) {
        free(new_node);
        return NULL;
    }
    
    if (value) {
        new_node->value = strdup(value);
        if (!new_node->value) {
            free(new_node->key);
            free(new_node);
            return NULL;
        }
    } else {
        new_node->value = NULL;
    }
    
    new_node->lru_node = NULL;
    
    /* 插入到链表头部 */
    new_node->next = ht->buckets[index];
    ht->buckets[index] = new_node;
    ht->size++;
    
    return new_node;
}

hash_node_t* ht_get(hash_table_t* ht, const char* key) {
    if (!ht || !key) {
        return NULL;
    }
    
    unsigned long hash = ht_hash(key);
    size_t index = hash % ht->capacity;
    
    hash_node_t* node = ht->buckets[index];
    while (node) {
        if (strcmp(node->key, key) == 0) {
            return node;
        }
        node = node->next;
    }
    
    return NULL;
}

int ht_delete(hash_table_t* ht, const char* key) {
    if (!ht || !key) {
        return -1;
    }
    
    unsigned long hash = ht_hash(key);
    size_t index = hash % ht->capacity;
    
    hash_node_t* node = ht->buckets[index];
    hash_node_t* prev = NULL;
    
    while (node) {
        if (strcmp(node->key, key) == 0) {
            /* 从链表中移除 */
            if (prev) {
                prev->next = node->next;
            } else {
                ht->buckets[index] = node->next;
            }
            
            free(node->key);
            free(node->value);
            free(node);
            ht->size--;
            
            return 0;
        }
        prev = node;
        node = node->next;
    }
    
    return -1; /* 未找到 */
}

int ht_remove_node(hash_table_t* ht, hash_node_t* target) {
    if (!ht || !target) {
        return -1;
    }
    
    unsigned long hash = ht_hash(target->key);
    size_t index = hash % ht->capacity;
    
    hash_node_t* node = ht->buckets[index];
    hash_node_t* prev = NULL;
    
    while (node) {
        if (node == target) {
            /* 从链表中移除（不释放内存） */
            if (prev) {
                prev->next = node->next;
            } else {
                ht->buckets[index] = node->next;
            }
            ht->size--;
            return 0;
        }
        prev = node;
        node = node->next;
    }
    
    return -1;
}
