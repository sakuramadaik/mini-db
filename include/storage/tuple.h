#pragma once
#include <stddef.h>
#include "storage/schema.h"
#include "storage/page_manager.h"

typedef struct {
    ColumnType type;
    bool is_null;
    union {
        uint32_t integer;
        int64_t bigint;
        bool boolean;
        const char *text;
    };
} Value;

int tuple_encode(const Schema *schema, const Value *values, size_t count, Tuple *out);
// 復号された文字列の所有者は tuple。tuple を再利用するまで有効。
int tuple_decode(const Schema *schema, const Tuple *tuple, Value *out, size_t capacity);
