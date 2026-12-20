# Database Manager

[進捗表](../progress.md) · [公開 API](../../include/storage/database_manager.h) · [Database](../../src/storage/database/database_manager.c) · [テスト](../../tests/storage/test_foundation.c) · [関連型](../../include/storage/database.h)

## 1. 目的・責務

## 2. 関連コンポーネント

```mermaid
flowchart TD
    U["呼び出し元"] --> D["Database"]
    D["Database"] --> C["Catalog"]
    D["Database"] --> Y["Recovery"]
    D["Database"] --> K["Checkpoint"]
    D["Database"] --> B["Buffer"]
    D["Database"] --> L["Log"]
    D["Database"] --> X["Disk"]
```

## 3. データ構造

| 構造体 | 型 | メンバ | 役割（自分） |
| --- | --- | --- | --- |
| `Database` | `DiskManager` | `disk` |  |
| `Database` | `LogManager` | `log` |  |
| `Database` | `BufferManager` | `buffer` |  |
| `Database` | `FreeSpaceManager` | `fsm` |  |
| `Database` | `TransactionManager` | `transaction` |  |
| `Database` | `uint64_t` | `rollback_generation` |  |

## 4. 公開 API

| 宣言 | 処理概要（自分） |
| --- | --- |
| `int database_open(Database *db, const char *path)` |  |
| `int database_sync(Database *db)` |  |
| `int database_close(Database *db)` |  |
| `int database_create_table(Database *db, const char *name, const Schema *schema, Table *out)` |  |
| `int database_open_table(Database *db, const char *name, Table *out)` |  |

## 5. 設計上のポイント・疑問点

### Database が所有するものは何か

### 開いた Database をコピーすると何が起こるか

### 終了時に処理が失敗したら何を確認するか
