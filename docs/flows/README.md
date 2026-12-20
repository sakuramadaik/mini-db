# 処理フロー

[進捗表](../progress.md) · [全体構成](../architecture.md)

図と表は同じ番号で対応する。矢印は主な呼び出しを示し、戻り値と一部の内部関数は省略した。SQL 名は対応する C API の操作を表す。

| 分類 | 処理 |
| --- | --- |
| database | [DB オープン（既存 DB）](database/open.md) |
| database | [DB クローズ（未確定 TX あり）](database/close.md) |
| ddl | [CREATE TABLE](ddl/create_table.md) |
| dml | [INSERT（既存ページに空きあり）](dml/insert.md) |
| dml | [SELECT（主キー検索）](dml/select.md) |
| dml | [UPDATE（行が別の場所へ移動する場合）](dml/update.md) |
| dml | [DELETE](dml/delete.md) |
| dml | [全件走査（先頭の 1 行を取得して終了）](dml/table_scan.md) |
| transaction | [BEGIN](transaction/begin.md) |
| transaction | [COMMIT](transaction/commit.md) |
| transaction | [ROLLBACK（既存ページ 1 枚を復元）](transaction/rollback.md) |
| maintenance | [Checkpoint](maintenance/checkpoint.md) |
| maintenance | [起動時復旧（初回 Checkpoint 前・未完了 TX あり）](maintenance/recovery.md) |
| maintenance | [ページ確保（ファイル拡張）](maintenance/page_allocation.md) |
| maintenance | [ページ追い出し（Dirty ページの置換）](maintenance/page_eviction.md) |
