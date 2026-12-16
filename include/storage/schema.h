#pragma once
#include <stdint.h>
#include <stdbool.h>

#define MAX_COLUMNS 32
#define NAME_BYTES 64
typedef enum { TYPE_INT = 1, TYPE_BIGINT, TYPE_BOOL, TYPE_VARCHAR } ColumnType;
typedef struct {
    char name[NAME_BYTES];
    uint16_t type, size;
    uint8_t nullable, primary_key;
} Column;
typedef struct {
    uint32_t column_count;
    Column columns[MAX_COLUMNS];
} Schema;
int schema_key(const Schema *);
