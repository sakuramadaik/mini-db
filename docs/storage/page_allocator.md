# Page Allocator

[進捗表](../progress.md) · [公開 API](../../include/storage/page_allocator.h) · [Allocator](../../src/storage/allocator/page_allocator.c) · [テスト](../../tests/storage/test_foundation.c) · [関連型](../../include/storage/page_manager.h)

## 1. 目的・責務

## 2. 関連コンポーネント

```mermaid
flowchart TD
    H["Heap"] --> A["Allocator"]
    I["B+ツリー"] --> A["Allocator"]
    C["Catalog"] --> A["Allocator"]
    A["Allocator"] --> B["Buffer"]
    A["Allocator"] --> P["Page"]
    A["Allocator"] --> L["Log"]
    A["Allocator"] --> X["Disk"]
    A["Allocator"] --> T["Transaction"]
    A["Allocator"] --> F["FSM"]
```

## 3. データ構造

| 構造体 | 型 | メンバ | 役割（自分） |
| --- | --- | --- | --- |
| `Page` | `PageHeader` | `h` |  |
| `Page` | `uint8_t` | `data[PAYLOAD]` |  |
| `PageHeader` | `PageId` | `id` |  |
| `PageHeader` | `uint16_t` | `type` |  |
| `PageHeader` | `PageId` | `owner` |  |
| `PageHeader` | `PageId` | `next` |  |
| `DiskManager` | `PageId` | `free_head` |  |
| `DiskManager` | `PageId` | `page_count` |  |

## 4. 公開 API

| 宣言 | 処理概要（自分） |
| --- | --- |
| `int page_allocate(Database *db, uint16_t type, PageId owner, Page *out)` |  |
| `int page_release(Database *db, PageId id)` |  |

## 5. 設計上のポイント・疑問点

### ページの解放とキャッシュの解放はどう違うか

### 再利用と拡張の判断はどこで行うか

### ページ追加の直前に異常終了したらどうなるか
