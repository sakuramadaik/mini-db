# B+ ツリー

[進捗表](../progress.md) · [公開 API](../../include/storage/bptree.h) · [B+ツリー](../../src/storage/index/bptree.c) · [テスト](../../tests/test_engine.c) · [関連型](../../include/storage/page_manager.h)

## 1. 目的・責務

## 2. 関連コンポーネント

```mermaid
flowchart TD
    R["Record"] --> I["B+ツリー"]
    I["B+ツリー"] --> B["Buffer"]
    I["B+ツリー"] --> A["Allocator"]
```

## 3. データ構造

| 構造体 | 型 | メンバ | 役割（自分） |
| --- | --- | --- | --- |
| `Entry` | `uint32_t` | `key` |  |
| `Entry` | `PageId` | `page` |  |
| `Entry` | `SlotId` | `slot` |  |
| `Entry` | `SlotId` | `reserved` |  |
| `Node` | `PageHeader` | `h` |  |
| `Node` | `Entry items[ORDER +` | `1]` |  |
| `RecordId` | `PageId` | `page_id` |  |
| `RecordId` | `SlotId` | `slot_id` |  |

## 4. 公開 API

| 宣言 | 処理概要（自分） |
| --- | --- |
| `int index_find(Database *, const TableInfo *, uint32_t, RecordId *)` |  |
| `int index_insert(Database *, TableInfo *, uint32_t, RecordId)` |  |
| `int index_remove(Database *, TableInfo *, uint32_t)` |  |
| `int index_relocate(Database *, TableInfo *, uint32_t, RecordId)` |  |
| `int index_range(Database *, const TableInfo *, uint32_t, uint32_t, RangeVisit, void *)` |  |

## 5. 設計上のポイント・疑問点

### 内部ノードと葉では Entry の意味がどう違うか

### 葉が満杯のときにキーを追加すると、親やルートにどう影響するか。

### 複数の葉にまたがる範囲検索は、どの位置から始まり、どの条件で止まるか。
