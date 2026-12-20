# Checkpoint

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_checkpoint.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant U as 呼び出し元
    participant K as Checkpoint
    participant B as Buffer
    participant D as Database
    participant L as Log
    participant X as Disk
    U->>K: checkpoint_execute()
    K->>B: buffer_has_pins()
    K->>D: database_sync()
    D->>L: log_flush()
    D->>B: buffer_flush()
    D->>X: file_sync_db()
    K->>L: log_append()
    K->>L: log_flush_until()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Checkpoint](../../../src/storage/checkpoint/checkpoint_manager.c) | `checkpoint_execute` |  |
| 2 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_has_pins` |  |
| 3 | [Database](../../../src/storage/database/database_manager.c) | `database_sync` |  |
| 4 | [Log](../../../src/storage/log/log_manager.c) | `log_flush` |  |
| 5 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_flush` |  |
| 6 | [Disk](../../../src/storage/disk/disk_manager.c) | `file_sync_db` |  |
| 7 | [Log](../../../src/storage/log/log_manager.c) | `log_append` |  |
| 8 | [Log](../../../src/storage/log/log_manager.c) | `log_flush_until` |  |

## 4. 処理上のポイント・疑問点

### 実行できる状態は何か

### 同期の順序を変えるとどうなるか

### 途中停止時の基準点はどこか
