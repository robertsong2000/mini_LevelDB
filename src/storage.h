/**
 * Mini LevelDB - Storage Internal Header
 * 
 * 二进制文件持久化存储实现
 */

#ifndef MINI_LEVELDB_STORAGE_H
#define MINI_LEVELDB_STORAGE_H

#include <stdint.h>
#include <stddef.h>

/* 文件魔数: "MLVD" */
#define STORAGE_MAGIC       0x44564C4D

/* 文件版本 */
#define STORAGE_VERSION     1

/* 文件头大小 */
#define STORAGE_HEADER_SIZE 64

/* 记录状态 */
#define RECORD_STATUS_DELETED   0x00
#define RECORD_STATUS_ACTIVE    0x01

/* 文件头结构（64字节） */
typedef struct {
    uint32_t magic;         /* 魔数: 0x4D4C5644 */
    uint16_t version;       /* 版本号 */
    uint16_t reserved1;     /* 保留 */
    uint64_t record_count;  /* 记录数量 */
    uint64_t file_size;     /* 文件大小 */
    uint64_t timestamp;     /* 最后修改时间戳 */
    uint8_t  reserved2[32]; /* 保留扩展 */
} storage_header_t;

/* 记录头结构 */
typedef struct {
    uint8_t  status;        /* 状态: 0x00=删除, 0x01=有效 */
    uint16_t key_len;       /* key长度 */
    uint16_t value_len;     /* value长度 */
} record_header_t;

/* 存储上下文 */
typedef struct storage storage_t;

/* 记录迭代回调函数 */
typedef int (*storage_record_callback)(const char* key, const char* value, void* ctx);

/**
 * 打开或创建存储文件
 * @param path 文件路径
 * @return 成功返回存储上下文，失败返回NULL
 */
storage_t* storage_open(const char* path);

/**
 * 关闭存储文件
 * @param storage 存储上下文
 */
void storage_close(storage_t* storage);

/**
 * 将键值对写入存储
 * @param storage 存储上下文
 * @param key     键
 * @param value   值
 * @return 成功返回0，失败返回错误码
 */
int storage_write_record(storage_t* storage, const char* key, const char* value);

/**
 * 写入删除标记
 * @param storage 存储上下文
 * @param key     键
 * @return 成功返回0，失败返回错误码
 */
int storage_write_tombstone(storage_t* storage, const char* key);

/**
 * 从存储中读取指定key的value
 * @param storage 存储上下文
 * @param key     键
 * @return 成功返回value副本（调用者负责释放），未找到返回NULL
 */
char* storage_read(storage_t* storage, const char* key);

/**
 * 遍历存储中所有有效记录
 * @param storage  存储上下文
 * @param callback 回调函数
 * @param ctx      用户上下文
 * @return 成功返回0，失败返回错误码
 */
int storage_foreach(storage_t* storage, storage_record_callback callback, void* ctx);

/**
 * 将数据写入临时文件并原子替换
 * 用于重写整个数据库文件
 * 
 * @param storage  存储上下文
 * @param callback 回调函数，用于遍历内存中的数据
 * @param ctx      用户上下文
 * @return 成功返回0，失败返回错误码
 */
int storage_rewrite(storage_t* storage, storage_record_callback callback, void* ctx);

/**
 * 同步数据到磁盘
 * @param storage 存储上下文
 * @return 成功返回0，失败返回错误码
 */
int storage_sync(storage_t* storage);

/**
 * 获取存储文件路径
 * @param storage 存储上下文
 * @return 文件路径
 */
const char* storage_get_path(storage_t* storage);

#endif /* MINI_LEVELDB_STORAGE_H */
