# DELETE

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
    U->>R: table_delete()
    R->>R: delete_row()
    R->>C: catalog_info()
    R->>I: index_find()
    R->>I: index_remove()
    R->>H: heap_delete()
    R->>C: catalog_save()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Record](../../../src/storage/record/record_manager.c) | `table_delete` |  |
| 2 | [Record](../../../src/storage/record/record_manager.c) | `delete_row` |  |
| 3 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `catalog_info` |  |
| 4 | [B+ツリー](../../../src/storage/index/bptree.c) | `index_find` |  |
| 5 | [B+ツリー](../../../src/storage/index/bptree.c) | `index_remove` |  |
| 6 | [Heap](../../../src/storage/heap/heap_manager.c) | `heap_delete` |  |
| 7 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `catalog_save` |  |

## 4. 処理上のポイント・疑問点

### 最後の行を削除すると何が変わるか

### 葉の結合はいつ起こるか

### 削除前の RecordId を再利用できるか
