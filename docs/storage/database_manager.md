# Database Manager

[進捗表](../progress.md) · [公開 API](../../include/storage/database_manager.h) · [Database](../../src/storage/database/database_manager.c) · [テスト](../../tests/storage/test_foundation.c) · [関連型](../../include/storage/database.h)

## 1. 目的・責務
バッファマネージャ、ログマネージャ、フリースペースマネージャ、トランザクションマネージャ、ディスクマネージャを一括で管理し、依存関係を注入する。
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
| `Database` | `DiskManager` | `disk` | データファイルにアクセスするためのポインタ |
| `Database` | `LogManager` | `log` | ログファイルへのポインタ |
| `Database` | `BufferManager` | `buffer` |メモリ上のバッファを保持  |
| `Database` | `FreeSpaceManager` | `fsm` | メモリ上の空き容量を保持 |
| `Database` | `TransactionManager` | `transaction` | トランザクション情報を保持 |
| `Database` | `uint64_t` | `rollback_generation` |  	ROLLBACKの完了ごとに更新される世代番号。ROLLBACK以前に開始されたTable Scanの無効化に使用する。|

## 4. 公開 API

| 宣言 | 処理概要（自分） |
| --- | --- |
| `int database_open(Database *db, const char *path)` | DB状態の初期化を行う。 |
| `int database_sync(Database *db)` | データファイル、ログファイルの永続化を行う。 |
| `int database_close(Database *db)` | DBを終了する。 |
| `int database_create_table(Database *db, const char *name, const Schema *schema, Table *out)` | テーブルの作成を行う |
| `int database_open_table(Database *db, const char *name, Table *out)` | テーブルのメタ情報をメモリ上にロードする。 |

## 5. 設計上のポイント・疑問点

### Database が所有するものは何か
ログデータ、データファイルのデータを扱うコンポーネントを所有している。

### 開いた Database をコピーすると何が起こるか
動的メモリのデータを直接は持っていないかも？（しっかりは確認できておらず）

### 終了時に処理が失敗したら何を確認するか
checkpointを実行する必要があるかなど？
