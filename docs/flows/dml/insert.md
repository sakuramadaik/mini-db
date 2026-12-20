# INSERT（既存ページに空きあり）

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_storage.c)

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
    participant F as FSM
    participant B as Buffer
    participant P as Page
    U->>R: table_insert()
    R->>R: insert_row()
    R->>C: catalog_info()
    R->>V: tuple_encode()
    R->>V: schema_key()
    R->>I: index_find()
    R->>H: heap_insert()
    H->>F: fsm_find()
    H->>B: buffer_load()
    H->>P: page_add()
    H->>B: buffer_store()
    H->>F: fsm_update()
    R->>I: index_insert()
    R->>C: catalog_save()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Record](../../../src/storage/record/record_manager.c) | `table_insert` |  |
| 2 | [Record](../../../src/storage/record/record_manager.c) | `insert_row` |  |
| 3 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `catalog_info` |  |
| 4 | [Schema・Tuple](../../../src/storage/record/tuple.c) | `tuple_encode` |  |
| 5 | [Schema・Tuple](../../../src/storage/record/tuple.c) | `schema_key` |  |
| 6 | [B+ツリー](../../../src/storage/index/bptree.c) | `index_find` |  |
| 7 | [Heap](../../../src/storage/heap/heap_manager.c) | `heap_insert` |  |
| 8 | [FSM](../../../src/storage/fsm/free_space_manager.c) | `fsm_find` |  |
| 9 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_load` |  |
| 10 | [Page](../../../src/storage/page/page_manager.c) | `page_add` |  |
| 11 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_store` |  |
| 12 | [FSM](../../../src/storage/fsm/free_space_manager.c) | `fsm_update` |  |
| 13 | [B+ツリー](../../../src/storage/index/bptree.c) | `index_insert` |  |
| 14 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `catalog_save` |  |

## 4. 処理上のポイント・疑問点

### 主キーが重複したらどこで止まるか

### 空きがない場合はどう進むか

### 索引の更新に失敗したら何を戻すか
