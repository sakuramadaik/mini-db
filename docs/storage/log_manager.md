# Log Manager

[Phase 3](../implementation/storage_v2.md) では単一 TX の履歴を `<DBパス>.wal` に保存する。
既存 DB に対応する WAL がなければ起動を拒否する。未完了 TX は [Recovery Manager](recovery_manager.md) が起動時に取り消す。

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
CLR は UNDO の LSN 8 B と復元ページ、CLR_META は BEGIN の LSN 8 B と復元する管理情報をこの順で持つ。その他はヘッダーのみ。

[公開 API](../../include/storage/log_manager.h) · [検証例](../../tests/storage/test_log_manager.c)

## DB 更新との連携

- BEGIN はページ数、カタログ先頭、空きリスト先頭、次のテーブル ID をこの順に各 4 B で記録する。META_UPDATE も同じ形式を使う。
- 既存ページの初回更新時は UNDO を追記する。更新のたびに REDO の LSN を PageLSN に設定し、CRC32C を計算したページ全体を記録してからフレームに反映する。
- 追い出しと一括 flush は共通の書き戻し処理で PageLSN までの同期を確認する。ファイル拡張では ALLOC_PAGE と META_UPDATE を同期してからサイズを変更する。
- COMMIT は [Transaction Manager](transaction_manager.md) が NO-FORCE 方式で処理する。[Checkpoint](checkpoint_manager.md) 完了時に復旧の基準点を更新する。ログの切り捨ては行わないため、更新回数に応じて WAL が増える。

[WAL 結合テスト](../../tests/storage/test_wal.c)

## WAL を読むときの注意

レコード全長は 48 B のヘッダーを含む。次の物理位置は現在位置に全長を足して求める。LSN は 1 ずつ増える。BEGIN と CHECKPOINT の PrevLSN は 0、CHECKPOINT の TX ID も 0。ページを対象としない記録のページ ID は 0。

WAL の CRC32C は [DB ページ](file_format.md) と同じ方式を使う。ファイル先頭、レコードヘッダー、データ領域を個別に検証する。完全なヘッダーを検証できてもデータが途中で終わる例は [障害試験](../implementation/storage_v2_faults.md) を参照。
