# mini-db 作業ガイド

C11 で実装する学習用 DBMS。全体像は [アーキテクチャ](docs/architecture.md)、
[v2 の物理配置](docs/storage/file_format.md) と [保存形式テスト](tests/storage/test_format_v2.c) を参照。
制約は [ストレージエンジン](docs/storage/engine.md) を参照する。
ストレージ v2 の実装時は [実装計画書](docs/implementation/storage_v2.md) で対象フェーズの方針・完了条件を確認する。


## 処理を追う入口

[ストレージ基盤](docs/storage/foundation.md) の使用例は [test_foundation.c](tests/storage/test_foundation.c)。新規コードの入口は `database_open`。

- CLI は [main.c](src/main.c) → [入力ループ](src/cli/cli.c) →
  [Parser](src/cli/parser.c) → [Executor](src/cli/executor.c) の順に追う。
  現在は `help` と `exit` に対応し、ストレージ層には未接続。
- DB 操作は [基本操作テスト](tests/storage/test_storage.c) が最小の使用例。
  `database_open` 後、テーブル作成と行更新には明示的な `transaction_begin` が必須。参照は IDLE でも可能。
  [更新境界テスト](tests/storage/test_explicit_tx.c) で操作の可否と TX ID を確認する。
- 行操作の窓口は [record_manager.h](include/storage/record_manager.h)。
  以下は目的別に実装を読む順番。

| 操作 | 主な関数 |
| --- | --- |
| 追加 | `table_insert` → `tuple_encode` → `index_find` → `heap_insert` → `index_insert` |
| 主キー検索と取得 | `table_find` → `table_read` → `tuple_decode` |
| 主キー範囲検索 | `table_range` → `index_range` |
| 更新 | `table_update` → `heap_replace`。行が移動する場合は `index_relocate` も確認 |
| 削除 | `table_delete` → `index_remove` → `heap_delete` |

## ストレージの実装

[README の設計書一覧](README.md) には学習用の下書きも含む。空欄は本人の記入用として残し、依頼に応じてレビュー・補足する。

公開ヘッダーは [include/storage/](include/storage/) にある。
型の追加時は [schema.h](include/storage/schema.h) と値の変換処理を合わせて確認する。

| 調べたいこと | 実装 |
| --- | --- |
| BEGIN・COMMIT・ROLLBACK | [transaction_manager.c](src/storage/transaction/transaction_manager.c) · [テスト](tests/storage/test_transaction.c) · [補償ログと再試行](tests/storage/test_clr.c) |
| WAL・書き戻し制御 | [log_manager.c](src/storage/log/log_manager.c) · [テスト](tests/storage/test_log_manager.c) · [結合テスト](tests/storage/test_wal.c) |
| Checkpoint・NO-FORCE | [checkpoint_manager.c](src/storage/checkpoint/checkpoint_manager.c) · [停止・再起動テスト](tests/storage/test_checkpoint.c) |
| 起動時の復旧 | [recovery_manager.c](src/storage/recovery/recovery_manager.c) · [異常終了テスト](tests/storage/test_recovery.c) |
| DB の開閉・同期 | [database_manager.c](src/storage/database/database_manager.c) |
| 空きページの再利用 | [page_allocator.c](src/storage/allocator/page_allocator.c) |
| 空き容量の検索 | [free_space_manager.c](src/storage/fsm/free_space_manager.c) |
| 全件走査 | [table_scan.c](src/storage/scan/table_scan.c) |
| テーブル定義とヒープ・索引の起点 | [catalog_manager.c](src/storage/catalog/catalog_manager.c) |
| 行操作、索引とカタログの更新順序 | [record_manager.c](src/storage/record/record_manager.c) |
| スキーマ検証、値とバイト列の変換 | [tuple.c](src/storage/record/tuple.c) |
| B+ツリーの検索、分割、結合 | [bptree.c](src/storage/index/bptree.c) |
| 格納先ページの探索とページ間のリンク | [heap_manager.c](src/storage/heap/heap_manager.c) |
| ページ内のスロットと空き領域 | [page_manager.c](src/storage/page/page_manager.c) · [設計書](docs/storage/page.md) |
| キャッシュ、書き戻し | [buffer_manager.c](src/storage/buffer/buffer_manager.c) |
| ファイルヘッダー、ページ入出力、同期 | [disk_manager.c](src/storage/disk/disk_manager.c) · [設計書](docs/storage/disk_manager.md) |

行操作の分担と更新時の行移動は [Record Manager の設計書](docs/storage/record.md) を参照する。

## ビルドと検証

[障害試験記録](docs/implementation/storage_v2_faults.md) と [SIGKILL・I/O 障害注入テスト](tests/storage/test_faults.c) を参照。

Linux、GCC、GNU Make を使用。リポジトリのルートで実行する。

```sh
make
make test
printf 'help\nexit\n' | ./mini-db
```

- [Makefile](Makefile) は `tests/` 配下の `test_*.c` を検出し、一時ディレクトリで実行する。
- [結合テスト](tests/test_engine.c) は複数テーブル、キャッシュ、索引、再オープン、ページ再利用を検証する。
- ファイルの配置や主要な入口、検証手順を変更した際は、この案内も更新する。
