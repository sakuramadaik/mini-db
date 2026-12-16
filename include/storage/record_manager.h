#ifndef RECORD_MANAGER_H
#define RECORD_MANAGER_H

#include "storage/bptree.h"

// 値はスキーマ順。更新時は主キーを含めて全列を指定する。
int table_insert(Table table, const Value *values, size_t count, RecordId *out);
int table_find(Table table, uint32_t key, RecordId *out);
// RecordId は物理位置。更新・削除後は再検索する。
int table_read(Table table, RecordId rid, Tuple *out);
int table_update(Table table, uint32_t key, const Value *values, size_t count);
int table_delete(Table table, uint32_t key);
// 両端を含む昇順走査。コールバックは読み取り専用で、非ゼロを返すと停止する。
int table_range(Table table, uint32_t low, uint32_t high, RangeVisit visit, void *context);

// 従来の id, code 用 API
typedef struct {
    DiskManager *disk;
} RecordManager;

void record_manager_init(RecordManager *rm, DiskManager *disk);

int record_insert(RecordManager *rm, const Record *record, RecordId *rid);

int record_find(RecordManager *rm, uint32_t id, RecordId *rid);

int record_read(RecordManager *rm, RecordId rid, Record *record);

int record_update(RecordManager *rm, uint32_t id, uint32_t new_code);

int record_delete(RecordManager *rm, uint32_t id);

#endif
