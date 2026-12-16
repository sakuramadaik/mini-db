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

STORAGE_SRCS := $(filter src/storage/%,$(SRCS))
TESTS := $(patsubst tests/%.c,build/tests/%,$(wildcard tests/test_*.c))

.PHONY: test
test: $(TESTS)
	@set -e; dir=$$(mktemp -d); mkdir -p "$$dir/tests/data"; \
	for test in $(abspath $(TESTS)); do (cd "$$dir" && "$$test"); done; \
	rm -rf "$$dir"

build/tests/%: tests/%.c $(STORAGE_SRCS) $(HEADERS) Makefile
	mkdir -p build/tests
	$(CC) $(CFLAGS) -UNDEBUG $< $(STORAGE_SRCS) -o $@
