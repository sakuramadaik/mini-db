# 全件走査（先頭の 1 行を取得して終了）

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_foundation.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant U as 呼び出し元
    participant S as Scan
    participant C as Catalog
    participant H as Heap
    participant B as Buffer
    participant P as Page
    U->>S: table_scan_begin()
    S->>C: catalog_info()
    S->>H: heap_cursor()
    U->>S: table_scan_next()
    S->>H: heap_next_page()
    H->>B: buffer_load()
    S->>P: page_next()
    U->>S: table_scan_end()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Scan](../../../src/storage/scan/table_scan.c) | `table_scan_begin` |  |
| 2 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `catalog_info` |  |
| 3 | [Heap](../../../src/storage/heap/heap_manager.c) | `heap_cursor` |  |
| 4 | [Scan](../../../src/storage/scan/table_scan.c) | `table_scan_next` |  |
| 5 | [Heap](../../../src/storage/heap/heap_manager.c) | `heap_next_page` |  |
| 6 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_load` |  |
| 7 | [Page](../../../src/storage/page/page_manager.c) | `page_next` |  |
| 8 | [Scan](../../../src/storage/scan/table_scan.c) | `table_scan_end` |  |

## 4. 処理上のポイント・疑問点

### 次の行の位置は誰が保持するか

### ページの終端をどう扱うか

### 途中で ROLLBACK するとどうなるか
