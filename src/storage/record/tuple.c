#include "storage/tuple.h"
#include <string.h>

int schema_key(const Schema *s)
{
    if (!s || s->column_count > MAX_COLUMNS)
        return -1;
    int key = -1;
    for (unsigned i = 0; i < s->column_count; i++) {
        const Column *c = &s->columns[i];
        if (!c->name[0] || !memchr(c->name, 0, NAME_BYTES) || c->type < TYPE_INT ||
            c->type > TYPE_VARCHAR || (c->type == TYPE_VARCHAR && !c->size))
            return -1;
        for (unsigned j = 0; j < i; j++)
            if (!strcmp(c->name, s->columns[j].name))
                return -1;
        if (c->primary_key) {
            if (c->nullable || key >= 0 || c->type != TYPE_INT)
                return -1;
            key = i;
        }
    }
    return key;
}

// Each value carries a byte length. Zero denotes NULL, strings include NUL.
int tuple_encode(const Schema *s, const Value *v, size_t count, Tuple *t)
{
    if (!v || schema_key(s) < 0 || count != s->column_count)
        return -1;
    t->size = 0;
    for (unsigned i = 0; i < count; i++, v++) {
        const Column *c = &s->columns[i];
        size_t n = 0;
        const void *data = NULL;
        if (v->type != c->type)
            return -1;
        if (v->is_null) {
            if (!c->nullable)
                return -1;
        } else
            switch (c->type) {
            case TYPE_INT:
                n = 4;
                data = &v->integer;
                break;
            case TYPE_BIGINT:
                n = 8;
                data = &v->bigint;
                break;
            case TYPE_BOOL:
                n = 1;
                data = &v->boolean;
                break;
            case TYPE_VARCHAR:
                if (!v->text)
                    return -1;
                n = strlen(v->text) + 1;
                if (n - 1 > c->size)
                    return -1;
                data = v->text;
                break;
            }
        if (t->size + 2 + n > MAX_TUPLE_SIZE)
            return -1;
        uint16_t len = n;
        memcpy(t->bytes + t->size, &len, 2);
        t->size += 2;
        if (n)
            memcpy(t->bytes + t->size, data, n);
        t->size += n;
    }
    return 0;
}

int tuple_decode(const Schema *s, const Tuple *t, Value *v, size_t count)
{
    if (!v || schema_key(s) < 0 || count < s->column_count || t->size > MAX_TUPLE_SIZE)
        return -1;
    size_t pos = 0;
    for (unsigned i = 0; i < s->column_count; i++, v++) {
        const Column *c = &s->columns[i];
        uint16_t n;
        if (pos + 2 > t->size)
            return -1;
        memcpy(&n, t->bytes + pos, 2);
        pos += 2;
        if (pos + n > t->size)
            return -1;
        *v = (Value){.type = c->type, .is_null = !n};
        if (!n) {
            if (!c->nullable)
                return -1;
            continue;
        }
        const uint8_t *p = t->bytes + pos;
        switch (c->type) {
        case TYPE_INT:
            if (n != 4)
                return -1;
            memcpy(&v->integer, p, n);
            break;
        case TYPE_BIGINT:
            if (n != 8)
                return -1;
            memcpy(&v->bigint, p, n);
            break;
        case TYPE_BOOL:
            if (n != 1 || *p > 1)
                return -1;
            v->boolean = *p;
            break;
        case TYPE_VARCHAR:
            if (n - 1 > c->size || p[n - 1] || memchr(p, 0, n - 1))
                return -1;
            v->text = (const char *)p;
            break;
        }
        pos += n;
    }
    return pos == t->size ? 0 : -1;
}
