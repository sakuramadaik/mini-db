# CREATE TABLE

[フロー一覧](../README.md) · [テスト](../../../tests/storage/test_explicit_tx.c)

## 1. 処理概要

## 2. シーケンス図

```mermaid
sequenceDiagram
    autonumber
    participant U as 呼び出し元
    participant D as Database
    participant C as Catalog
    participant V as Schema・Tuple
    participant A as Allocator
    participant B as Buffer
    participant T as Transaction
    U->>D: database_create_table()
    D->>C: catalog_create()
    C->>C: create_table()
    C->>C: catalog_open()
    C->>V: schema_key()
    C->>A: page_allocate()
    C->>B: buffer_store()
    C->>T: transaction_log_metadata()
```

## 3. 処理ステップ

| No. | 呼び出し先 | 関数 | 処理内容（自分） |
| --- | --- | --- | --- |
| 1 | [Database](../../../src/storage/database/database_manager.c) | `database_create_table` |  |
| 2 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `catalog_create` |  |
| 3 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `create_table` |  |
| 4 | [Catalog](../../../src/storage/catalog/catalog_manager.c) | `catalog_open` |  |
| 5 | [Schema・Tuple](../../../src/storage/record/tuple.c) | `schema_key` |  |
| 6 | [Allocator](../../../src/storage/allocator/page_allocator.c) | `page_allocate` |  |
| 7 | [Buffer](../../../src/storage/buffer/buffer_manager.c) | `buffer_store` |  |
| 8 | [Transaction](../../../src/storage/transaction/transaction_manager.c) | `transaction_log_metadata` |  |

## 4. 処理上のポイント・疑問点

### 名前の重複はいつ分かるか

### カタログの先頭はどう変わるか

### 取消時に何を戻すか
