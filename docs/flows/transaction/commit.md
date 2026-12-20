# COMMIT

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_wal.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant U as 呼び出し元
    participant T as Transaction
    participant B as Buffer
    participant L as Log
    U->>T: transaction_commit()
    T->>B: buffer_has_pins()
    T->>L: log_append()
    T->>L: log_flush_until()
    T->>T: finish()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `transaction_commit` |  |
| 2 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_has_pins` |  |
| 3 | [Log](../../../src/storage/log/log_manager.c) | `log_append` |  |
| 4 | [Log](../../../src/storage/log/log_manager.c) | `log_flush_until` |  |
| 5 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `finish` |  |

## 4. 処理上のポイント・疑問点

### 成功時点で何が永続化されているか

### Dirty ページはどうなるか

### 同期に失敗したらどう判断するか
