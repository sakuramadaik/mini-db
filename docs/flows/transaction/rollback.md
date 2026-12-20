# ROLLBACK（既存ページ 1 枚を復元）

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_clr.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant U as 呼び出し元
    participant T as Transaction
    participant B as Buffer
    participant F as FSM
    participant L as Log
    participant X as Disk
    U->>T: transaction_rollback()
    T->>B: buffer_discard_transaction()
    T->>F: fsm_destroy()
    T->>L: log_append()
    T->>T: restore_pages()
    T->>L: log_append_clr()
    T->>L: log_flush_until()
    T->>X: file_write_frame()
    T->>T: restore_metadata()
    T->>L: log_append()
    T->>L: log_flush_until()
    T->>X: file_truncate_pages()
    T->>X: file_sync_db()
    T->>L: log_append()
    T->>L: log_flush_until()
    T->>T: finish()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `transaction_rollback` |  |
| 2 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_discard_transaction` |  |
| 3 | [FSM](../../../src/storage/fsm/free_space_manager.c) | `fsm_destroy` |  |
| 4 | [Log](../../../src/storage/log/log_manager.c) | `log_append` |  |
| 5 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `restore_pages` |  |
| 6 | [Log](../../../src/storage/log/log_manager.c) | `log_append_clr` |  |
| 7 | [Log](../../../src/storage/log/log_manager.c) | `log_flush_until` |  |
| 8 | [Disk](../../../src/storage/disk/disk_manager.c) | `file_write_frame` |  |
| 9 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `restore_metadata` |  |
| 10 | [Log](../../../src/storage/log/log_manager.c) | `log_append` |  |
| 11 | [Log](../../../src/storage/log/log_manager.c) | `log_flush_until` |  |
| 12 | [Disk](../../../src/storage/disk/disk_manager.c) | `file_truncate_pages` |  |
| 13 | [Disk](../../../src/storage/disk/disk_manager.c) | `file_sync_db` |  |
| 14 | [Log](../../../src/storage/log/log_manager.c) | `log_append` |  |
| 15 | [Log](../../../src/storage/log/log_manager.c) | `log_flush_until` |  |
| 16 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `finish` |  |

## 4. 処理上のポイント・疑問点

### UNDO の順序はどう決まるか

### 再試行時に CLR をどう扱うか

### 前の確定済みページはどうなるか
