# UPDATE（行が別の場所へ移動する場合）

[フロー一覧](../README.md) · [テスト](../../../tests/test_engine.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant U as 呼び出し元
    participant R as Record
    participant C as Catalog
    participant V as Schema・Tuple
    participant I as B+ツリー
    participant H as Heap
    U->>R: table_update()
    R->>R: update_row()
    R->>C: catalog_info()
    R->>V: tuple_encode()
    R->>V: schema_key()
    R->>I: index_find()
    R->>H: heap_replace()
    R->>H: heap_insert()
    R->>I: index_relocate()
    R->>H: heap_delete()
    R->>C: catalog_save()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Record](../../../src/storage/record/record_manager.c) | `table_update` |  |
| 2 | [Record](../../../src/storage/record/record_manager.c) | `update_row` |  |
| 3 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `catalog_info` |  |
| 4 | [Schema・Tuple](../../../src/storage/record/tuple.c) | `tuple_encode` |  |
| 5 | [Schema・Tuple](../../../src/storage/record/tuple.c) | `schema_key` |  |
| 6 | [B+ツリー](../../../src/storage/index/bptree.c) | `index_find` |  |
| 7 | [Heap](../../../src/storage/heap/heap_manager.c) | `heap_replace` |  |
| 8 | [Heap](../../../src/storage/heap/heap_manager.c) | `heap_insert` |  |
| 9 | [B+ツリー](../../../src/storage/index/bptree.c) | `index_relocate` |  |
| 10 | [Heap](../../../src/storage/heap/heap_manager.c) | `heap_delete` |  |
| 11 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `catalog_save` |  |

## 4. 処理上のポイント・疑問点

### その場で更新できる条件は何か

### RecordId はどう変わるか

### 移動途中の失敗で何を戻すか
