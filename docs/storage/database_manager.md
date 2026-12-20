# Database Manager

[進捗表](../progress.md) · [公開 API](../../include/storage/database_manager.h) · [実装](../../src/storage/database/database_manager.c) · [Database の定義](../../include/storage/database.h) · [テスト](../../tests/storage/test_foundation.c)

## 1. 目的・責務

Database Manager は、DB を開いてから閉じるまで、各マネージャの初期化・連携・終了を管理する。例えば、オープン時に Buffer Manager が使う Disk Manager、Log Manager、Transaction Manager への参照を設定する。これがこの実装での依存関係の注入にあたる。

## 2. 関連コンポーネント

矢印は Database Manager からの主な呼び出しを示す。各マネージャの状態をどこに保持するかは次節で扱う。

```mermaid
flowchart TD
    U["呼び出し元"] --> D["Database Manager"]
    D -->|テーブル作成・取得| C["Catalog Manager"]
    D -->|既存 DB の復旧| R["Recovery Manager"]
    D -->|終了時の同期| K["Checkpoint Manager"]
    D -->|未確定の変更を取消| T["Transaction Manager"]
    D -->|ページの書き戻し| B["Buffer Manager"]
    D -->|WAL の開閉・同期| L["Log Manager"]
    D -->|DB ファイルの開閉・同期| X["Disk Manager"]
    D -->|終了時の解放| F["Free Space Manager"]
```

## 3. データ構造

`Database` は DB ごとの実行状態をまとめる構造体。先頭の 5 メンバには、各マネージャの構造体が直接埋め込まれている。

| 型 | メンバ | 役割 |
| --- | --- | --- |
| `DiskManager` | `disk` | DB ファイルの記述子、ページ数、カタログや空きリストの先頭などを保持する |
| `LogManager` | `log` | WAL ファイルの記述子、ログバッファへのポインタ、書き込み・同期済みの LSN などを保持する |
| `BufferManager` | `buffer` | ページのコピー、Dirty 状態、pin 数をフレームごとに管理する |
| `FreeSpaceManager` | `fsm` | テーブルごとに、各ヒープページへ挿入できるバイト数をメモリ上で管理する |
| `TransactionManager` | `transaction` | TX の状態と ID、開始時の管理情報、UNDO 配列などを保持する |
| `uint64_t` | `rollback_generation` | ROLLBACK 完了ごとに増える世代番号。[Table Scan](../../src/storage/scan/table_scan.c) が走査開始時の値と比較し、古い走査の続行を拒否する |

## 4. 公開 API

| 宣言 | 処理概要 |
| --- | --- |
| `int database_open(Database *db, const char *path)` | DB と対応する WAL を開き、内部参照を設定する。新規 DB は初期化し、既存 DB は復旧してから利用可能にする |
| `int database_sync(Database *db)` | WAL を同期し、Dirty ページ、DB ヘッダーの順に書き出して DB を同期する。未確定の TX は確定しない |
| `int database_close(Database *db)` | 通常は未確定の変更を ROLLBACK し、Checkpoint を実行してファイルとメモリを解放する。失敗時の扱いは次節を参照 |
| `int database_create_table(Database *db, const char *name, const Schema *schema, Table *out)` | 明示的な BEGIN 後に Catalog Manager へテーブル作成を依頼し、成功時に `out` へ `Table` を返す |
| `int database_open_table(Database *db, const char *name, Table *out)` | IDLE または ACTIVE で名前からカタログを検索し、`out` に DB への参照とカタログのページ ID を返す |

各 API は成功時に 0 を返す。テーブル名の重複は `RECORD_DUPLICATE`、検索対象なしは `RECORD_NOT_FOUND`。列定義や索引のルートが必要なときは、取得した `Table` を [catalog_info](../../src/storage/catalog/catalog_manager.c) に渡して `TableInfo` を取得する。

## 5. 設計上のポイント・疑問点

### Database が所有するものは何か

呼び出し元が `Database` の置き場所を用意する。開いている間は、その中の各マネージャがファイル記述子や動的に確保したメモリを管理する。例えば `db.log.buffer` は WAL 用に確保した領域を指し、終了時に Log Manager が解放する。

### 開いた Database をコピーすると何が起こるか

`Database db;` を用意して `database_open(&db, path)` が成功した直後は、次の関係が成り立つ。

```c
db.buffer.disk == &db.disk
```

ここで `Database copy = db;` とすると、ポインタの値もそのままコピーされる。

```c
copy.buffer.disk == &db.disk       // 元の構造体を指す
copy.buffer.disk != &copy.disk     // コピー先には切り替わらない
copy.log.buffer == db.log.buffer   // 同じ動的メモリを指す
```

片方を閉じると、もう片方に解放済みのメモリへの参照が残り、二重解放の危険もある。開いた `Database` はコピーや移動をせず、関数には `Database *` を渡す。

### 終了時に処理が失敗したら何を確認するか

`database_close` が `-1` を返したら、まず DB がまだ開いているかを確認する。現実装では、開いていた DB の終了処理が完了すると `db.buffer.disk` が `NULL` になる。

| 原因 | DB の状態 | 対応 |
| --- | --- | --- |
| pin が残っている | 開いたまま | pin を解除し、再度閉じる |
| ROLLBACK に失敗 | 開いたまま | I/O エラーなどの原因を解消し、再度閉じて取消を再試行する |
| COMMIT の同期結果が不明（`TX_COMMITTING`） | ROLLBACK と Checkpoint を行わず終了 | 再オープンして確定結果を確認する |
| Checkpoint やファイルのクローズに失敗 | 終了処理済み | 同じハンドルで再実行せず、原因を調べてから再オープンする |

[オープンの流れ](../flows/database/open.md) · [クローズの流れ](../flows/database/close.md) · [COMMIT 同期失敗のテスト](../../tests/storage/test_wal.c)
