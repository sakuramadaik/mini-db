# Catalog Manager

[進捗表](../progress.md) · [公開 API](../../include/storage/catalog_manager.h) · [Catalog](../../src/storage/catalog/catalog_manager.c) · [テスト](../../tests/test_engine.c)

## 1. 目的・責務

## 2. 関連コンポーネント

```mermaid
flowchart TD
    D["Database"] --> C["Catalog"]
    R["Record"] --> C["Catalog"]
    S["Scan"] --> C["Catalog"]
    C["Catalog"] --> A["Allocator"]
    C["Catalog"] --> B["Buffer"]
    C["Catalog"] --> M["Schema"]
    C["Catalog"] --> T["Transaction"]
```

## 3. データ構造

| 構造体 | 型 | メンバ | 役割（自分） |
| --- | --- | --- | --- |
| `Table` | `Database *` | `db` |  |
| `Table` | `PageId` | `catalog_id` |  |
| `TableInfo` | `uint32_t` | `id` |  |
| `TableInfo` | `char` | `name[NAME_BYTES]` |  |
| `TableInfo` | `Schema` | `schema` |  |
| `TableInfo` | `PageId` | `first` |  |
| `TableInfo` | `PageId` | `last` |  |
| `TableInfo` | `PageId` | `root` |  |

## 4. 公開 API

| 宣言 | 処理概要（自分） |
| --- | --- |
| `int catalog_create(Database *db, const char *name, const Schema *schema, Table *out)` |  |
| `int catalog_open(Database *db, const char *name, Table *out)` |  |
| `int catalog_info(Table table, TableInfo *out)` |  |
| `int catalog_save(Table table, const TableInfo *info)` |  |

## 5. 設計上のポイント・疑問点

### Table と TableInfo の寿命はどう違うか

### 2つのテーブルを順に作成した後、最初のテーブル名を指定するとどのページをたどるか。

### 取得した TableInfo を変更した場合、再オープン後にも残すにはどの操作が必要か。
