# 設計書の作成進捗

[ドキュメント一覧](README.md) · [処理フロー一覧](flows/README.md)

「作成時の状態」は初期の記載量。「自分の記入」と「レビュー」は学習の進捗として、終わった列に ✓ を入れる。本文のある資料も理解度は未判定。

## コンポーネント（17 件）

| 設計書 | 作成時の状態 | 自分の記入 | レビュー |
| --- | --- | --- | --- |
| [Database Manager](storage/database_manager.md) | 雛形 | ✓ | ✓ |
| [Page Allocator](storage/page_allocator.md) | 雛形 |  |  |
| [Free Space Manager](storage/free_space_manager.md) | 雛形 |  |  |
| [Table Scan](storage/table_scan.md) | 雛形 |  |  |
| [Catalog Manager](storage/catalog_manager.md) | 雛形 | ✓ | ✓ |
| [B+ ツリー](storage/bptree.md) | 雛形 |  |  |
| [Schema](storage/schema.md) | 雛形 |  |  |
| [Tuple](storage/tuple.md) | 雛形 |  |  |
| [Disk Manager](storage/disk_manager.md) | 本文あり |  |  |
| [Page Manager](storage/page.md) | 本文あり |  |  |
| [Buffer Manager](storage/buffer_manager.md) | 本文あり |  |  |
| [Heap Manager](storage/heap_manager.md) | 本文あり |  |  |
| [Record Manager](storage/record.md) | 本文あり |  |  |
| [Transaction Manager](storage/transaction_manager.md) | 本文あり |  |  |
| [Log Manager](storage/log_manager.md) | 本文あり |  |  |
| [Recovery Manager](storage/recovery_manager.md) | 本文あり |  |  |
| [Checkpoint Manager](storage/checkpoint_manager.md) | 本文あり |  |  |

## 処理フロー（15 件）

| 設計書 | 作成時の状態 | 自分の記入 | レビュー |
| --- | --- | --- | --- |
| [DB オープン（既存 DB）](flows/database/open.md) | 雛形 |  |  |
| [DB クローズ（未確定 TX あり）](flows/database/close.md) | 雛形 |  |  |
| [CREATE TABLE](flows/ddl/create_table.md) | 雛形 |  |  |
| [INSERT（既存ページに空きあり）](flows/dml/insert.md) | 雛形 |  |  |
| [SELECT（主キー検索）](flows/dml/select.md) | 雛形 |  |  |
| [UPDATE（行が別の場所へ移動する場合）](flows/dml/update.md) | 雛形 |  |  |
| [DELETE](flows/dml/delete.md) | 雛形 |  |  |
| [全件走査（先頭の 1 行を取得して終了）](flows/dml/table_scan.md) | 雛形 |  |  |
| [BEGIN](flows/transaction/begin.md) | 雛形 |  |  |
| [COMMIT](flows/transaction/commit.md) | 雛形 |  |  |
| [ROLLBACK（既存ページ 1 枚を復元）](flows/transaction/rollback.md) | 雛形 |  |  |
| [Checkpoint](flows/maintenance/checkpoint.md) | 雛形 |  |  |
| [起動時復旧（初回 Checkpoint 前・未完了 TX あり）](flows/maintenance/recovery.md) | 雛形 |  |  |
| [ページ確保（ファイル拡張）](flows/maintenance/page_allocation.md) | 雛形 |  |  |
| [ページ追い出し（Dirty ページの置換）](flows/maintenance/page_eviction.md) | 雛形 |  |  |

## 保存形式（5 件）

| 設計書 | 作成時の状態 | 自分の記入 | レビュー |
| --- | --- | --- | --- |
| [DB ファイル v2](formats/database_file.md) | 雛形 |  |  |
| [WAL ファイル](formats/wal_file.md) | 雛形 |  |  |
| [ヒープページ](formats/page_layout.md) | 雛形 |  |  |
| [Tuple の保存形式](formats/tuple_layout.md) | 雛形 |  |  |
| [B+ ツリーのページ](formats/index_layout.md) | 雛形 |  |  |

## 理論・学習ノート（5 件）

| 設計書 | 作成時の状態 | 自分の記入 | レビュー |
| --- | --- | --- | --- |
| [トランザクション](concepts/transaction.md) | 見出しのみ |  |  |
| [WAL](concepts/wal.md) | 見出しのみ |  |  |
| [障害復旧](concepts/recovery.md) | 見出しのみ |  |  |
| [バッファ管理](concepts/buffer_management.md) | 見出しのみ |  |  |
| [B+ ツリー](concepts/bptree.md) | 見出しのみ |  |  |
