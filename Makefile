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