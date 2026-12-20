# WAL ファイル

[進捗表](../progress.md) · [Log](../../src/storage/log/log_manager.c)

## 1. 概要

## 2. データレイアウト

```text
[File header: 32 B][Record 1] … [Record n]
Record = [Header: 48 B][Payload: N B]
```

### ファイル先頭基準

| 位置（B） | 長さ（B） | フィールド | 役割（自分） |
| --- | --- | --- | --- |
| 0 | 4 | `MWAL` |  |
| 4 | 4 | `version` |  |
| 8 | 4 | `page_size` |  |
| 12 | 16 | `database_id` |  |
| 28 | 4 | `CRC32C` |  |

### 各レコード先頭基準

| 位置（B） | 長さ（B） | フィールド | 役割（自分） |
| --- | --- | --- | --- |
| 0 | 4 | `length` |  |
| 4 | 4 | `type` |  |
| 8 | 8 | `LSN` |  |
| 16 | 8 | `transaction_id` |  |
| 24 | 8 | `prev_lsn` |  |
| 32 | 4 | `page_id` |  |
| 36 | 4 | `reserved` |  |
| 40 | 4 | `payload_crc` |  |
| 44 | 4 | `header_crc` |  |
| 48 | N | `payload` |  |

## 3. 設計上のポイント・疑問点

### LSN と物理位置はどう違うか

### 種別によってデータ長はどう変わるか

### 不完全な末尾をどこまで判定できるか
