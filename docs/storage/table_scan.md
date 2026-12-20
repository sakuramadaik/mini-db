# Table Scan

[進捗表](../progress.md) · [公開 API](../../include/storage/table_scan.h) · [Scan](../../src/storage/scan/table_scan.c) · [テスト](../../tests/storage/test_transaction.c) · [関連型](../../include/storage/heap_manager.h)

## 1. 目的・責務

## 2. 関連コンポーネント

```mermaid
flowchart TD
    U["呼び出し元"] --> S["Scan"]
    S["Scan"] --> C["Catalog"]
    S["Scan"] --> H["Heap"]
    S["Scan"] --> P["Page"]
    H["Heap"] --> B["Buffer"]
```

## 3. データ構造

| 構造体 | 型 | メンバ | 役割（自分） |
| --- | --- | --- | --- |
| `TableScan` | `HeapCursor` | `cursor` |  |
| `TableScan` | `uint64_t` | `rollback_generation` |  |
| `TableScan` | `Page` | `page` |  |
| `TableScan` | `SlotId` | `slot` |  |
| `TableScan` | `bool` | `loaded` |  |
| `HeapCursor` | `Database *` | `db` |  |
| `HeapCursor` | `PageId` | `owner` |  |
| `HeapCursor` | `PageId` | `prev` |  |
| `HeapCursor` | `PageId` | `next` |  |
| `HeapCursor` | `PageId` | `last` |  |
| `HeapCursor` | `uint32_t` | `remaining` |  |

## 4. 公開 API

| 宣言 | 処理概要（自分） |
| --- | --- |
| `int table_scan_begin(Table table, TableScan *scan)` |  |
| `int table_scan_next(TableScan *scan, Tuple *row, RecordId *rid)` |  |
| `void table_scan_end(TableScan *scan)` |  |

## 5. 設計上のポイント・疑問点

### 走査の進捗をどこに保存するか

### 主キー順と走査順はどう違うか

### 取消後のカーソルを使うとどうなるか
