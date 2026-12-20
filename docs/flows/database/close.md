# DB クローズ（未確定 TX あり）

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_checkpoint.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant U as 呼び出し元
    participant D as Database
    participant T as Transaction
    participant K as Checkpoint
    participant L as Log
    participant F as FSM
    participant X as Disk
    U->>D: database_close()
    D->>T: transaction_rollback()
    D->>K: checkpoint_execute()
    D->>L: log_close()
    D->>F: fsm_destroy()
    D->>X: file_close_db()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Database](../../../src/storage/database/database_manager.c) | `database_close` |  |
| 2 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `transaction_rollback` |  |
| 3 | [Checkpoint](../../../src/storage/checkpoint/checkpoint_manager.c) | `checkpoint_execute` |  |
| 4 | [Log](../../../src/storage/log/log_manager.c) | `log_close` |  |
| 5 | [FSM](../../../src/storage/fsm/free_space_manager.c) | `fsm_destroy` |  |
| 6 | [Disk](../../../src/storage/disk/disk_manager.c) | `file_close_db` |  |

## 4. 処理上のポイント・疑問点

### pin が残る場合はどうなるか

### 取消失敗後に何を再試行できるか

### COMMITTING の場合はどう異なるか
