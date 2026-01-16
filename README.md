# Mini LevelDB

高性能可持久化迷你键值对存储引擎，模拟简化版 LevelDB 的核心功能。

## 特性

- **核心 CRUD 操作**：put、get、delete、batch_operate
- **LRU 缓存**：基于哈希表 + 双向链表，默认容量 1024 条目
- **数据持久化**：二进制文件格式，支持手动刷盘
- **线程安全**：使用 pthread 互斥锁保护共享数据结构
- **错误处理**：统一错误码枚举，详细错误信息
- **纯 C 实现**：无第三方依赖

## 编译

### 环境要求

- GCC 或 Clang 编译器
- POSIX 兼容系统 (Linux/macOS)
- pthread 库

### 编译命令

```bash
make all      # 编译库和测试程序
make lib      # 只编译静态库
make tests    # 编译测试程序
make clean    # 清理构建文件
```

编译产物：
- `build/libkvstore.a` - 静态库
- `build/test_*` - 测试程序

## 运行测试

```bash
make test     # 运行所有测试

# 单独运行
./build/test_basic    # 基础功能测试 (46项)
./build/test_lru      # LRU 缓存测试 (28项)
./build/test_storage  # 持久化测试 (30项)
./build/test_thread   # 线程安全测试 (12项)
```

### 内存检测

```bash
make memcheck  # 使用 Valgrind 检测内存泄漏
```

## API 接口

### 头文件

```c
#include "kvstore.h"
#include "error_codes.h"
```

### 配置结构

```c
typedef struct {
    size_t cache_capacity;  // 缓存容量，默认 1024
    const char* db_path;    // 数据库路径，默认 "kvstore.db"
} kvstore_config_t;
```

### 生命周期管理

```c
// 打开数据库（传 NULL 使用默认配置）
kvstore_t* kv_open(const kvstore_config_t* config);

// 关闭数据库（自动刷盘）
void kv_close(kvstore_t* store);
```

### CRUD 操作

```c
// 插入或更新，成功返回 0
int kv_put(kvstore_t* store, const char* key, const char* value);

// 查询，返回值需要调用者 free()，不存在返回 NULL
char* kv_get(kvstore_t* store, const char* key);

// 删除，成功返回 0，不存在返回 KV_ERR_NOT_FOUND
int kv_delete(kvstore_t* store, const char* key);

// 批量操作
typedef struct {
    operation_type_t type;  // OP_PUT 或 OP_DELETE
    const char* key;
    const char* value;      // DELETE 时可为 NULL
} operation_t;

int kv_batch_operate(kvstore_t* store, operation_t* oper_list, int count);
```

### 持久化

```c
// 手动刷盘，将内存数据写入磁盘
int kv_flush(kvstore_t* store);
```

### 辅助函数

```c
// 获取缓存条目数量
int kv_size(kvstore_t* store);

// 检查 key 是否存在，存在返回 1，不存在返回 0
int kv_exists(kvstore_t* store, const char* key);

// 获取错误描述
const char* kv_strerror(kvstore_error_t err);
```

## 使用示例

```c
#include <stdio.h>
#include <stdlib.h>
#include "kvstore.h"

int main() {
    // 配置
    kvstore_config_t config = {
        .cache_capacity = 1024,
        .db_path = "mydata.db"
    };
    
    // 打开数据库
    kvstore_t* store = kv_open(&config);
    if (!store) {
        fprintf(stderr, "Failed to open database\n");
        return 1;
    }
    
    // 写入数据
    kv_put(store, "name", "Mini LevelDB");
    kv_put(store, "version", "1.0");
    
    // 读取数据
    char* value = kv_get(store, "name");
    if (value) {
        printf("name = %s\n", value);
        free(value);  // 调用者负责释放
    }
    
    // 批量操作
    operation_t ops[] = {
        {OP_PUT, "key1", "value1"},
        {OP_PUT, "key2", "value2"},
        {OP_DELETE, "version", NULL}
    };
    kv_batch_operate(store, ops, 3);
    
    // 手动刷盘
    kv_flush(store);
    
    // 关闭数据库
    kv_close(store);
    
    return 0;
}
```

### 编译示例

```bash
gcc -I./include example.c -L./build -lkvstore -lpthread -o example
```

## 错误码

| 错误码 | 值 | 描述 |
|--------|-----|------|
| KV_SUCCESS | 0 | 成功 |
| KV_ERR_NULL_PARAM | -1 | 空指针参数 |
| KV_ERR_KEY_TOO_LONG | -2 | key 超过 1024 字节 |
| KV_ERR_VALUE_TOO_LONG | -3 | value 超过 1024 字节 |
| KV_ERR_INVALID_KEY | -4 | 无效的 key |
| KV_ERR_INVALID_OPERATION | -6 | 无效操作类型 |
| KV_ERR_NOT_FOUND | -11 | key 不存在 |
| KV_ERR_FILE_OPEN | -12 | 文件打开失败 |
| KV_ERR_FILE_READ | -13 | 文件读取失败 |
| KV_ERR_FILE_WRITE | -14 | 文件写入失败 |
| KV_ERR_FILE_CORRUPT | -15 | 文件损坏 |
| KV_ERR_OUT_OF_MEMORY | -21 | 内存分配失败 |
| KV_ERR_NOT_OPEN | -31 | 数据库未打开 |

## 技术架构

### 数据结构

**LRU 缓存**：哈希表 + 双向链表
- 哈希表：O(1) 平均查找时间，DJB2 哈希算法，链地址法解决冲突
- 双向链表：维护访问顺序，头部最近访问，尾部最久未访问
- 淘汰策略：缓存满时移除尾部节点

**持久化存储**：二进制文件格式
- 文件头 (64字节)：魔数、版本、记录数、时间戳
- 记录格式：[status:1B][key_len:2B][val_len:2B][key][value]
- 刷盘策略：合并磁盘和缓存数据，原子替换文件

### 线程安全

- 使用 pthread_mutex_t 全局互斥锁
- 所有 API 入口加锁，退出解锁
- get() 返回的字符串在锁内复制

### 内存管理

- 手动管理动态内存 (malloc/free)
- 函数入口验证参数有效性
- get() 返回值由调用者负责释放

## 约束

| 约束项 | 限制 |
|--------|------|
| key 最大长度 | 1024 字节 |
| value 最大长度 | 1024 字节 |
| 默认缓存容量 | 1024 条目 |
| 字符编码 | UTF-8 |
| 空字符串 | 支持空 key/value |

## 项目结构

```
mini_LevelDB/
├── include/
│   ├── kvstore.h         # 公共 API 定义
│   └── error_codes.h     # 错误码枚举
├── src/
│   ├── kvstore.c         # 主 API 实现（协调层）
│   ├── lru_cache.c/h     # LRU 缓存（双向链表+哈希表）
│   ├── hash_table.c/h    # 哈希表（DJB2+链地址法）
│   ├── storage.c/h       # 持久化存储（二进制格式）
│   └── utils.c           # 工具函数
├── tests/
│   ├── test_basic.c      # 基础功能测试
│   ├── test_lru.c        # LRU 缓存测试
│   ├── test_storage.c    # 持久化测试
│   └── test_thread.c     # 线程安全测试
├── build/                # 编译产物
├── Makefile
├── .gitignore
└── README.md
```

## 许可证

MIT License
