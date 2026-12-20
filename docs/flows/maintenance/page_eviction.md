# ページ追い出し（Dirty ページの置換）

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_wal.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant H as Heap
    participant B as Buffer
    participant L as Log
    participant X as Disk
    H->>B: buffer_load()
    B->>B: pin()
    B->>B: write_back()
    B->>L: log_flush_until()
    B->>X: file_write_frame()
    B->>X: disk_read_page()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_load` |  |
| 2 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `pin` |  |
| 3 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `write_back` |  |
| 4 | [Log](../../../src/storage/log/log_manager.c) | `log_flush_until` |  |
| 5 | [Disk](../../../src/storage/disk/disk_manager.c) | `file_write_frame` |  |
| 6 | [Disk](../../../src/storage/disk/disk_manager.c) | `disk_read_page` |  |

## 4. 処理上のポイント・疑問点

### どのフレームを選ぶか

### 全件 pin 中ならどうなるか

### WAL 同期が失敗したらどうなるか
