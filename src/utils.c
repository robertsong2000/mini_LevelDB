/**
 * Mini LevelDB - Utility Functions
 */

#include "../include/error_codes.h"

/* 错误码描述字符串 */
const char* kv_strerror(kvstore_error_t err) {
    switch (err) {
        case KV_SUCCESS:
            return "Success";
        case KV_ERR_NULL_PARAM:
            return "Null parameter";
        case KV_ERR_KEY_TOO_LONG:
            return "Key too long";
        case KV_ERR_VALUE_TOO_LONG:
            return "Value too long";
        case KV_ERR_INVALID_KEY:
            return "Invalid key";
        case KV_ERR_INVALID_VALUE:
            return "Invalid value";
        case KV_ERR_INVALID_OPERATION:
            return "Invalid operation";
        case KV_ERR_NOT_FOUND:
            return "Key not found";
        case KV_ERR_FILE_OPEN:
            return "Failed to open file";
        case KV_ERR_FILE_READ:
            return "Failed to read file";
        case KV_ERR_FILE_WRITE:
            return "Failed to write file";
        case KV_ERR_FILE_CORRUPT:
            return "File corrupted";
        case KV_ERR_DISK_FULL:
            return "Disk full";
        case KV_ERR_OUT_OF_MEMORY:
            return "Out of memory";
        case KV_ERR_NOT_OPEN:
            return "Database not open";
        case KV_ERR_ALREADY_OPEN:
            return "Database already open";
        case KV_ERR_LOCK_FAILED:
            return "Lock failed";
        case KV_ERR_UNKNOWN:
        default:
            return "Unknown error";
    }
}
