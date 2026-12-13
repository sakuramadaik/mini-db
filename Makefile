CC = gcc
CFLAGS = -std=c17 -Wall -Wextra -g
TARGET = mini-db
SRC = src/main.c

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET)

.PHONY: clean

clean:
	rm -f $(TARGET)
