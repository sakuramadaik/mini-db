# Checkpoint Manager

[公開 API](../../include/storage/checkpoint_manager.h) · [実装](../../src/storage/checkpoint/checkpoint_manager.c) · [テスト](../../tests/storage/test_checkpoint.c)

`checkpoint_execute(&db)` は、確定済みの変更を DB ファイルに反映し、次回の復旧を始める位置を WAL に記録する。DB が開いていて、トランザクションが IDLE かつ pin がないときに実行できる。成功時は 0、失敗時は -1 を返す。

## 処理順序

1. `database_sync` が WAL を同期する。
2. Dirty ページを書き戻し、管理情報をヘッダーに保存して DB を fsync する。
3. CHECKPOINT を WAL に追記し、その LSN まで同期する。

明示的な呼び出しに加え、既存 DB の起動時復旧が完了したときと正常終了時に実行する。終了時に未確定の変更があれば、先に ROLLBACK を完了する。`database_sync` 単独では復旧の基準点は更新されない。

## COMMIT と ROLLBACK

NO-FORCE では COMMIT レコードまでの WAL 同期で確定する。BEGIN でも全ページを書き戻さない。例えば TX1 がページ A と B を更新して確定し、続く TX2 が A だけを変更して取り消すと、A は TX2 の UNDO から TX1 の値に戻る。B は TX1 の Dirty フレームを保持する。次の Checkpoint までに異常終了しても、確定済みの値は WAL から復元できる。

## 再起動

新しい CHECKPOINT が残っていなければ、直前の有効な記録を使う。初回記録前は WAL 先頭から復旧する。チェックサムやヘッダーの破損でログの境界を安全に判定できない場合は起動を拒否する。

WAL は切り捨てない。[Recovery Manager](recovery_manager.md) は通常、最後の CHECKPOINT より後の更新を解析する。基準点以前のページが破損し、以降のログに復元用イメージがない場合は保持している全履歴を使う。

## 失敗時の基準点

`pending_checkpoint` は追記済みで同期未確認の LSN。WAL 同期が成功し、その LSN が永続化済みの範囲に入ると `history.checkpoint_lsn` が進む。同期結果が不明なまま停止した場合は、再起動時に実際に読み取れた完全な記録から基準点を決める。[同期境界の試験](../implementation/storage_v2_faults.md)
