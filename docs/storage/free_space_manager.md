# Free Space Manager

[進捗表](../progress.md) · [公開 API](../../include/storage/free_space_manager.h) · [FSM](../../src/storage/fsm/free_space_manager.c) · [テスト](../../tests/storage/test_foundation.c)

## 1. 目的・責務

## 2. 関連コンポーネント

```mermaid
flowchart TD
    H["Heap"] --> F["FSM"]
    A["Allocator"] --> F["FSM"]
    T["Transaction"] --> F["FSM"]
    F["FSM"] --> P["Page"]
```

## 3. データ構造

| 構造体 | 型 | メンバ | 役割（自分） |
| --- | --- | --- | --- |
| `FreeSpaceManager` | `struct SpaceEntry *` | `entries` |  |
| `FreeSpaceManager` | `size_t` | `capacity` |  |
| `FreeSpaceManager` | `struct SpaceMap *` | `tables` |  |
| `SpaceMap` | `uint32_t` | `owner` |  |
| `SpaceMap` | `PageId` | `heads[BUCKET_COUNT]` |  |
| `SpaceMap` | `struct SpaceMap *` | `next` |  |
| `SpaceEntry` | `SpaceMap *` | `map` |  |
| `SpaceEntry` | `PageId` | `prev` |  |
| `SpaceEntry` | `PageId` | `next` |  |
| `SpaceEntry` | `uint16_t` | `available` |  |

## 4. 公開 API

| 宣言 | 処理概要（自分） |
| --- | --- |
| `void fsm_destroy(FreeSpaceManager *fsm)` |  |
| `bool fsm_ready(const FreeSpaceManager *fsm, uint32_t owner)` |  |
| `void fsm_invalidate(FreeSpaceManager *fsm, uint32_t owner)` |  |
| `int fsm_init_table(FreeSpaceManager *fsm, uint32_t owner)` |  |
| `PageId fsm_find(const FreeSpaceManager *fsm, uint32_t owner, uint16_t required)` |  |
| `int fsm_update(FreeSpaceManager *fsm, const Page *page)` |  |
| `void fsm_remove(FreeSpaceManager *fsm, PageId id)` |  |

## 5. 設計上のポイント・疑問点

### 空きページとページ内の空き容量はどう違うか

### 候補のページに行が入らない場合はどうするか

### 再構築のタイミングはいつか
