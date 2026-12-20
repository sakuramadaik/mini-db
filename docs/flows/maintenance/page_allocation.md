# ページ確保（ファイル拡張）

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_wal.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant H as Heap
    participant A as Allocator
    participant P as Page
    participant B as Buffer
    participant L as Log
    participant T as Transaction
    participant X as Disk
    H->>A: page_allocate()
    A->>P: page_init()
    A->>B: buffer_can_replace()
    A->>L: log_append_page()
    A->>T: transaction_log_metadata()
    A->>L: log_flush()
    A->>X: disk_allocate_page()
    A->>P: page_init()
    A->>B: buffer_store()
    A->>B: buffer_load()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Allocator](../../../src/storage/allocator/page_allocator.c) | `page_allocate` |  |
| 2 | [Page](../../../src/storage/page/page_manager.c) | `page_init` |  |
| 3 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_can_replace` |  |
| 4 | [Log](../../../src/storage/log/log_manager.c) | `log_append_page` |  |
| 5 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `transaction_log_metadata` |  |
| 6 | [Log](../../../src/storage/log/log_manager.c) | `log_flush` |  |
| 7 | [Disk](../../../src/storage/disk/disk_manager.c) | `disk_allocate_page` |  |
| 8 | [Page](../../../src/storage/page/page_manager.c) | `page_init` |  |
| 9 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_store` |  |
| 10 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_load` |  |

## 4. 処理上のポイント・疑問点

### 空きリストがある場合の違いは何か

### サイズ変更前に何を同期するか

### 追加ページはどう取り消すか
