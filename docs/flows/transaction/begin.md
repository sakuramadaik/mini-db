# BEGIN

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_explicit_tx.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant U as 呼び出し元
    participant T as Transaction
    participant B as Buffer
    participant L as Log
    U->>T: transaction_begin()
    T->>B: buffer_has_pins()
    T->>T: append_metadata()
    T->>L: log_append()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `transaction_begin` |  |
| 2 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_has_pins` |  |
| 3 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `append_metadata` |  |
| 4 | [Log](../../../src/storage/log/log_manager.c) | `log_append` |  |

## 4. 処理上のポイント・疑問点

### 開始時に何を退避するか

### TX ID はいつ決まるか

### 二重開始はどう扱うか
