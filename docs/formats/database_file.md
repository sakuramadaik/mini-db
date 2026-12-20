# DB ファイル v2

[進捗表](../progress.md) · [Disk](../../src/storage/disk/disk_manager.c)

## 1. 概要

## 2. データレイアウト

```text
[0: FileHeader][1: Page] … [n: Page]
       4096 B     4096 B      4096 B
```

### ページ 0 の先頭基準

| 位置（B） | 長さ（B） | フィールド | 役割（自分） |
| --- | --- | --- | --- |
| 0 | 4 | `magic` |  |
| 4 | 4 | `version` |  |
| 8 | 4 | `size` |  |
| 12 | 4 | `count` |  |
| 16 | 4 | `catalog` |  |
| 20 | 4 | `free_head` |  |
| 24 | 4 | `next_table` |  |
| 28 | 4 | `reserved0` |  |
| 32 | 4 | `checksum` |  |
| 36 | 4 | `reserved1` |  |
| 40 | 8 | `metadata_lsn` |  |
| 48 | 16 | `database_id` |  |
| 64 | 4032 | `reserved` |  |

## 3. 設計上のポイント・疑問点

### ページ ID から位置をどう求めるか

### ヘッダーと実サイズがずれるのはいつか

### 識別情報の破損をどう扱うか
