CC = gcc
CFLAGS = -Wall -Wextra -g -std=c11 -Iinclude

TARGET = mini-db

SRCS := $(shell find src -type f -name '*.c')
HEADERS := $(shell find include -type f -name '*.h')

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRCS) $(HEADERS) Makefile
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET)

clean:
	rm -f $(TARGET)

info:
	@echo "Sources:"
	@echo $(SRCS)
	@echo "Headers:"
	@echo $(HEADERS)

# Storage System
STORAGE_SRCS := \
    src/storage/disk/disk_manager.c \
    src/storage/page/page_manager.c \
    src/storage/record/record_manager.c

# Test
TEST_SRC := tests/storage/test_storage.c
TEST_BIN := build/tests/test_storage

.PHONY: test

test:
	mkdir -p build/tests tests/data
	$(CC) -std=c11 -Wall -Wextra -g -Iinclude \
	    $(TEST_SRC) $(STORAGE_SRCS) -o $(TEST_BIN)
	./$(TEST_BIN)