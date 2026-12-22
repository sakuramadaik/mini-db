# Catalog Manager

[進捗表](../progress.md) · [公開 API](../../include/storage/catalog_manager.h) · [Catalog](../../src/storage/catalog/catalog_manager.c) · [テスト](../../tests/test_engine.c)

## 1. 目的・責務
テーブルの情報を扱い、管理する。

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
| `Table` | `Database *` | `db` | databaseへのポインタ |
| `Table` | `PageId` | `catalog_id` | カタログIDを持つことでカタログページの探索コストを軽減する |
| `TableInfo` | `uint32_t` | `id` | テーブルのID |
| `TableInfo` | `char` | `name[NAME_BYTES]` | テーブル名|
| `TableInfo` | `Schema` | `schema` | テーブル内の構造の情報を持つ|
| `TableInfo` | `PageId` | `first` |どのページに格納されているか（先頭） |
| `TableInfo` | `PageId` | `last` | どのページに格納されているか（末尾） |
| `TableInfo` | `PageId` | `root` | インデックスのページID |

## 4. 公開 API

| 宣言 | 処理概要（自分） |
| --- | --- |
| `int catalog_create(Database *db, const char *name, const Schema *schema, Table *out)` | カタログの作成 |
| `int catalog_open(Database *db, const char *name, Table *out)` | カタログへのアクセス情報を取得する |
| `int catalog_info(Table table, TableInfo *out)` | カタログの情報を取得する |
| `int catalog_save(Table table, const TableInfo *info)` |カタログの情報を更新する  |

## 5. 設計上のポイント・疑問点

### Table と TableInfo の寿命はどう違うか
    TableはcatalogIDを持ち、DBを開いている間メモリ上で保持できる。TableInfoはバッファマネージャによって管理され、キャッシュ上に残る。しかし、必要に応じて追い出しが発生する。

### 2つのテーブルを順に作成した後、最初のテーブル名を指定するとどのページをたどるか。
最後のページ→最初のページ

### 取得した TableInfo を変更した場合、再オープン後にも残すにはどの操作が必要か。
Commit ？