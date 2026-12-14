CC = gcc
CFLAGS = -Wall -Wextra -g -std=c11 -Iinclude

TARGET = mydb
SRCS = src/main.c \
       src/cli.c \
       src/parser.c \
       src/executor.c

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRCS) $(wildcard include/*.h)
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET)

clean:
	rm -f $(TARGET)