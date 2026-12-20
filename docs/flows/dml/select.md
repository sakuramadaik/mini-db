# SELECT（主キー検索）

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_storage.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant U as 呼び出し元
    participant R as Record
    participant C as Catalog
    participant I as B+ツリー
    participant H as Heap
    participant B as Buffer
    participant P as Page
    participant V as Schema・Tuple
    U->>R: table_find()
    R->>C: catalog_info()
    R->>I: index_find()
    U->>R: table_read()
    R->>C: catalog_info()
    R->>H: heap_read()
    H->>B: buffer_load()
    H->>P: page_get()
    U->>V: tuple_decode()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Record](../../../src/storage/record/record_manager.c) | `table_find` |  |
| 2 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `catalog_info` |  |
| 3 | [B+ツリー](../../../src/storage/index/bptree.c) | `index_find` |  |
| 4 | [Record](../../../src/storage/record/record_manager.c) | `table_read` |  |
| 5 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `catalog_info` |  |
| 6 | [Heap](../../../src/storage/heap/heap_manager.c) | `heap_read` |  |
| 7 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_load` |  |
| 8 | [Page](../../../src/storage/page/page_manager.c) | `page_get` |  |
| 9 | [Schema・Tuple](../../../src/storage/record/tuple.c) | `tuple_decode` |  |

## 4. 処理上のポイント・疑問点

### 検索と取得の間に何を渡すか

### 主キーがなければどうなるか

### キャッシュにない場合はどう進むか
