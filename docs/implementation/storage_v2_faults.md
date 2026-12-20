# ストレージ v2 障害試験記録

[Phase 8 の計画](storage_v2.md) · [全体構成](../architecture.md) · [追加テスト](../../tests/storage/test_faults.c)

Phase 7 完了時点の実装（`944a1b4`）にテストを追加して実行した。通常ビルドと AddressSanitizer・UndefinedBehaviorSanitizer 付きビルドで、各 12 本のテストプログラムがすべて成功した。CLI の `help` と `exit` も確認した。

## 判定方法

`test_faults.c` は 16 フレームに対して 1 ページ 1 行のデータを 20 行用意する。18 通りの条件で子プロセスを SIGKILL し、親は終了シグナルを確認後、同じ DB を開き直す。意図しないアサーション失敗は SIGKILL と区別する。

- 全件走査で各キーが 1 回だけ現れること、数値と文字列、主キー検索で得た RecordId と行内容を照合する。
- TX が IDLE に戻り、未確定のテーブルや追加行が残っていないことを確認する。
- Database ID、カタログ先頭、空きリスト先頭、次のテーブル ID、ページ数と実ファイルサイズを比較する。

## 試験結果

| 停止位置・故障 | 確認できた結果 | 主な試験 |
| --- | --- | --- |
| BEGIN 直後、INSERT・UPDATE・DELETE、テーブル作成後 | 開始前の行とカタログを復元した | [faults](../../tests/storage/test_faults.c) |
| 未確定ページの追い出し | 変更後の PageLSN がディスクにあり、WAL 同期済みであることを停止前に確認。再起動後に取消を確認した | [faults](../../tests/storage/test_faults.c) |
| ページ追加・再利用、索引の分割・結合 | 未確定のテーブルが消え、元の 200 キー、走査件数、空きリスト先頭、ページ数が戻った | [recovery](../../tests/storage/test_recovery.c) |
| COMMIT 成功後、DB 反映前 | ディスク上で旧値を確認して停止。再起動後に確定値を読めた | [faults](../../tests/storage/test_faults.c)・[checkpoint](../../tests/storage/test_checkpoint.c) |
| ROLLBACK 中、REDO 書き込み後、CLR・CLR_META 同期後 | 復旧中に再停止しても同じ確定状態に戻った。再試行で CLR が重複しなかった | [recovery](../../tests/storage/test_recovery.c)・[clr](../../tests/storage/test_clr.c) |
| Checkpoint の WAL 同期処理後、DB 同期後、完了記録の fsync 直前・直後 | 各境界で停止しても確定値を復元した。DB・完了記録の fsync 失敗時に成功を返さず、メモリ上の完了 LSN は進まなかった | [faults](../../tests/storage/test_faults.c)・[checkpoint](../../tests/storage/test_checkpoint.c) |
| WAL の短い書き込み後に EIO、WAL の fsync 失敗 | 未保護のページはディスク上で不変。完全なヘッダーと途中までの UNDO が残る場合は未完の末尾を除去できた | [faults](../../tests/storage/test_faults.c)・[wal](../../tests/storage/test_wal.c) |
| WAL のヘッダー不足・CRC 不正・別 DB の WAL・WAL 欠落 | 安全なログ境界や DB との対応を確認できず起動を拒否した | [log_manager](../../tests/storage/test_log_manager.c)・[faults](../../tests/storage/test_faults.c)・[recovery](../../tests/storage/test_recovery.c) |
| 古いヘッダーと欠けたページ、PageLSN 破損、DB ヘッダー CRC 不正 | 通常ページを WAL から修復し、識別情報を信頼できない DB は拒否した | [format_v2](../../tests/storage/test_format_v2.c)・[recovery](../../tests/storage/test_recovery.c)・[faults](../../tests/storage/test_faults.c) |

## COMMIT の失敗をどう読むか

COMMIT 書き込み前の EIO では再起動後に旧値が残った。一方、書き込み完了後に fsync だけを失敗させると、OS キャッシュ上の完全な COMMIT を再起動時に読み取れたため、新しい値が残った。両方とも呼び出し元には失敗を返し、TX_COMMITTING のまま ROLLBACK を拒否した。結果が不明なときは再オープンして値を確認する。

## 再現方法

Linux、GCC、GNU Make と GNU ld の `--wrap` を使用。障害注入はテストバイナリだけで行う。フラグ変更時も再コンパイルするため `-B` を指定する。

```sh
make -B all test CFLAGS='-Wall -Wextra -Werror -g -std=c11 -Iinclude -fsanitize=address,undefined -no-pie -O1'
make -B all test
printf 'help\nexit\n' | ./mini-db
```

## 未検証の条件

- SIGKILL 後も OS キャッシュは残る。OS クラッシュ、実機の電源断、デバイス内の書き込み順序や揮発性キャッシュは未検証。
- 部分書き込みは代表的な位置で再現した。全バイト境界、同時多重破損、実際の容量枯渇、媒体喪失は未検証。
- Checkpoint 開始時は既に COMMIT まで同期済みの場合があり、最初の WAL 同期処理は fsync を省略できる。テストでは関数の完了位置で停止した。
