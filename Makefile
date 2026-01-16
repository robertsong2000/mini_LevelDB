# Mini LevelDB Makefile

CC = gcc
CFLAGS = -Wall -Wextra -O2 -g -I./include
LDFLAGS = -lpthread

# 源文件目录
SRC_DIR = src
TEST_DIR = tests
BUILD_DIR = build

# 源文件
SRCS = $(SRC_DIR)/kvstore.c \
       $(SRC_DIR)/lru_cache.c \
       $(SRC_DIR)/hash_table.c \
       $(SRC_DIR)/storage.c \
       $(SRC_DIR)/utils.c

# 目标文件
OBJS = $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(SRCS))

# 静态库
LIB = $(BUILD_DIR)/libkvstore.a

# 测试程序
TEST_BASIC = $(BUILD_DIR)/test_basic
TEST_LRU = $(BUILD_DIR)/test_lru
TEST_STORAGE = $(BUILD_DIR)/test_storage
TEST_THREAD = $(BUILD_DIR)/test_thread

.PHONY: all clean tests lib

all: lib tests

# 创建构建目录
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# 编译源文件
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# 创建静态库
lib: $(BUILD_DIR) $(OBJS)
	ar rcs $(LIB) $(OBJS)

# 编译测试程序
tests: lib $(TEST_BASIC) $(TEST_LRU) $(TEST_STORAGE) $(TEST_THREAD)

$(TEST_BASIC): $(TEST_DIR)/test_basic.c $(LIB)
	$(CC) $(CFLAGS) $< -L$(BUILD_DIR) -lkvstore $(LDFLAGS) -o $@

$(TEST_LRU): $(TEST_DIR)/test_lru.c $(LIB)
	$(CC) $(CFLAGS) $< -L$(BUILD_DIR) -lkvstore $(LDFLAGS) -o $@

$(TEST_STORAGE): $(TEST_DIR)/test_storage.c $(LIB)
	$(CC) $(CFLAGS) $< -L$(BUILD_DIR) -lkvstore $(LDFLAGS) -o $@

$(TEST_THREAD): $(TEST_DIR)/test_thread.c $(LIB)
	$(CC) $(CFLAGS) $< -L$(BUILD_DIR) -lkvstore $(LDFLAGS) -o $@

# 运行所有测试
test: tests
	@echo "=== Running Basic Tests ==="
	./$(TEST_BASIC)
	@echo ""
	@echo "=== Running LRU Tests ==="
	./$(TEST_LRU)
	@echo ""
	@echo "=== Running Storage Tests ==="
	./$(TEST_STORAGE)
	@echo ""
	@echo "=== Running Thread Tests ==="
	./$(TEST_THREAD)
	@echo ""
	@echo "=== All Tests Passed ==="

# 清理
clean:
	rm -rf $(BUILD_DIR)
	rm -f *.db *.db.tmp

# 内存检测
memcheck: tests
	valgrind --leak-check=full --show-leak-kinds=all ./$(TEST_BASIC)
