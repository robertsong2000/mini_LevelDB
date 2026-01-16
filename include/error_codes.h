/**
 * Mini LevelDB - Error Codes Definition
 * 
 * 统一错误码枚举，所有API返回值遵循此定义
 */

#ifndef MINI_LEVELDB_ERROR_CODES_H
#define MINI_LEVELDB_ERROR_CODES_H

/* 错误码枚举 */
typedef enum {
    KV_SUCCESS              = 0,    /* 操作成功 */
    
    /* 参数错误 (-1 ~ -10) */
    KV_ERR_NULL_PARAM       = -1,   /* 空指针参数 */
    KV_ERR_KEY_TOO_LONG     = -2,   /* key超过最大长度限制 */
    KV_ERR_VALUE_TOO_LONG   = -3,   /* value超过最大长度限制 */
    KV_ERR_INVALID_KEY      = -4,   /* 无效的key */
    KV_ERR_INVALID_VALUE    = -5,   /* 无效的value */
    KV_ERR_INVALID_OPERATION = -6,  /* 无效的操作类型 */
    
    /* 存储错误 (-11 ~ -20) */
    KV_ERR_NOT_FOUND        = -11,  /* key不存在 */
    KV_ERR_FILE_OPEN        = -12,  /* 文件打开失败 */
    KV_ERR_FILE_READ        = -13,  /* 文件读取失败 */
    KV_ERR_FILE_WRITE       = -14,  /* 文件写入失败 */
    KV_ERR_FILE_CORRUPT     = -15,  /* 文件损坏 */
    KV_ERR_DISK_FULL        = -16,  /* 磁盘空间不足 */
    
    /* 内存错误 (-21 ~ -30) */
    KV_ERR_OUT_OF_MEMORY    = -21,  /* 内存分配失败 */
    
    /* 状态错误 (-31 ~ -40) */
    KV_ERR_NOT_OPEN         = -31,  /* 数据库未打开 */
    KV_ERR_ALREADY_OPEN     = -32,  /* 数据库已打开 */
    KV_ERR_LOCK_FAILED      = -33,  /* 加锁失败 */
    
    /* 其他错误 */
    KV_ERR_UNKNOWN          = -99   /* 未知错误 */
} kvstore_error_t;

/* 获取错误码对应的描述字符串 */
const char* kv_strerror(kvstore_error_t err);

#endif /* MINI_LEVELDB_ERROR_CODES_H */
