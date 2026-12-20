# DB オープン（既存 DB）

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_recovery.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant U as 呼び出し元
    participant D as Database
    participant X as Disk
    participant L as Log
    participant Y as Recovery
    participant K as Checkpoint
    U->>D: database_open()
    D->>X: file_open_db()
    D->>L: log_open()
    D->>Y: recovery_run()
    Y->>K: checkpoint_execute()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Database](../../../src/storage/database/database_manager.c) | `database_open` |  |
| 2 | [Disk](../../../src/storage/disk/disk_manager.c) | `file_open_db` |  |
| 3 | [Log](../../../src/storage/log/log_manager.c) | `log_open` |  |
| 4 | [Recovery](../../../src/storage/recovery/recovery_manager.c) | `recovery_run` |  |
| 5 | [Checkpoint](../../../src/storage/checkpoint/checkpoint_manager.c) | `checkpoint_execute` |  |

## 4. 処理上のポイント・疑問点

### 新規作成時は何が変わるか

### サイズの検査をいつ行うか

### WAL がなければどうなるか
