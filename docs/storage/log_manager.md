# Log Manager

[Phase 3](../implementation/storage_v2.md) では単一 TX の履歴を `<DBパス>.wal` に保存する。
DB 更新からのログ生成と、ページ書き戻し前の同期は Phase 4 で接続する。

## 処理の流れ

1. 新規作成には `log_create`、既存ファイルには `log_open` を使う。どちらにも DB パスと Database ID を渡す。既存 WAL の上書きや欠落時の自動作成は行わない。
2. `log_append` は LSN と同じ TX の直前の LSN を設定し、64 KiB のバッファに追記する。BEGIN で TX ID を採番する。LSN と TX ID は 1 から始まる。
3. 空きが不足するとバッファをファイルに書き出し、`written_lsn` を進める。`log_flush_until` は指定 LSN 以上まで同期し、fsync 成功後に `durable_lsn` を進める。`log_flush` と `log_close` は末尾まで同期する。
4. `log_read` はバイト位置を指定して 1 件読み、`log_scan` は先頭から順に検証してコールバックに渡す。どちらも未同期のバッファを含む。

再オープン時は全件を走査して採番、TX の進行状態、最後の CHECKPOINT の LSN を復元する。
ヘッダーと連番、TX のつながりが正しく、最後のデータ部分だけが不足した場合に限り、そのレコードの先頭まで切り詰める。
ヘッダー不足、CRC 不一致、別 DB の WAL はオープンを拒否する。

## 保存形式

数値はリトルエンディアン。括弧内は各ヘッダー先頭からのバイト位置。

| 領域 | 項目 |
| --- | --- |
| ファイル先頭 32 B | MWAL (0)、WAL 形式バージョン 1 (4)、ページサイズ (8)、Database ID (12)、先頭 28 B の CRC32C (28) |
| 各レコード先頭 48 B | 全長 (0)、種別 (4)、LSN (8)、TX ID (16)、PrevLSN (24)、ページ ID (32)、予約 0 (36)、データの CRC32C (40)、先頭 44 B の CRC32C (44) |

BEGIN と META_UPDATE は管理情報 16 B、UNDO・REDO・ALLOC_PAGE はページ 4096 B を持つ。
CLR と CLR_META は対応する LSN 8 B とページまたは管理情報を持つ。その他はヘッダーのみ。

[公開 API](../../include/storage/log_manager.h) · [検証例](../../tests/storage/test_log_manager.c)
