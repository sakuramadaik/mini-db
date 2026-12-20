# 起動時復旧（初回 Checkpoint 前・未完了 TX あり）

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_recovery.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant D as Database
    participant Y as Recovery
    participant L as Log
    participant T as Transaction
    participant X as Disk
    participant K as Checkpoint
    D->>Y: recovery_run()
    Y->>L: log_scan()
    L->>Y: analyze()
    Y->>Y: redo()
    Y->>T: transaction_rollback()
    Y->>X: disk_get_page_count()
    Y->>K: checkpoint_execute()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Recovery](../../../src/storage/recovery/recovery_manager.c) | `recovery_run` |  |
| 2 | [Log](../../../src/storage/log/log_manager.c) | `log_scan` |  |
| 3 | [Recovery](../../../src/storage/recovery/recovery_manager.c) | `analyze` |  |
| 4 | [Recovery](../../../src/storage/recovery/recovery_manager.c) | `redo` |  |
| 5 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `transaction_rollback` |  |
| 6 | [Disk](../../../src/storage/disk/disk_manager.c) | `disk_get_page_count` |  |
| 7 | [Checkpoint](../../../src/storage/checkpoint/checkpoint_manager.c) | `checkpoint_execute` |  |

## 4. 処理上のポイント・疑問点

### どこから解析を開始するか

### 再利用されたページをどう識別するか

### 復旧中の再停止にどう対処するか
