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
TESTS := $(patsubst tests/%.c,build/tests/%,$(shell find tests -type f -name 'test_*.c'))

.PHONY: test
test: $(TESTS)
	@set -e; dir=$$(mktemp -d); \
	for test in $(abspath $(TESTS)); do (cd "$$dir" && "$$test"); done; \
	rm -rf "$$dir"

build/tests/storage/test_faults: LDFLAGS += -Wl,--wrap=pwrite64 -Wl,--wrap=fsync -Wl,--wrap=log_flush
build/tests/storage/test_checkpoint: LDFLAGS += -Wl,--wrap=file_sync_db
build/tests/storage/test_recovery: LDFLAGS += -Wl,--wrap=disk_write_page -Wl,--wrap=log_flush_until

build/tests/%: tests/%.c $(STORAGE_SRCS) $(HEADERS) Makefile
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -UNDEBUG $< $(STORAGE_SRCS) $(LDFLAGS) -o $@
