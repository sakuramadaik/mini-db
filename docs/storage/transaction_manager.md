# Transaction Manager

[公開 API](../../include/storage/transaction_manager.h) · [実装](../../src/storage/transaction/transaction_manager.c) · [テスト](../../tests/storage/test_transaction.c)

1 つの Database で同時に開始できるトランザクションは 1 つ。明示的に BEGIN した範囲で、行操作とテーブル作成をまとめて取り消せる。テーブル作成・行更新・ページ確保と解放には BEGIN が必須。IDLE ではテーブル取得、検索、全件走査が可能。自動コミットは行わない。

`transaction_id` は新規作成時に 0。BEGIN 成功時に 1 から順に採番し、COMMIT と ROLLBACK 後も最後の番号を保持する。二重 BEGIN では進まず、64 bit の上限では開始を拒否する。再オープン時は [Log Manager](log_manager.md) が WAL 上の TX ID を復元する。[検証例](../../tests/storage/test_explicit_tx.c)

| 呼び出し | 処理 |
| --- | --- |
| `transaction_begin(&db)` | 先行する変更を同期し、ページ数、カタログ先頭、空きページ先頭、次のテーブル ID を退避 |
| `transaction_commit(&db)` | 更新ログ → DB 全体（FORCE）→ COMMIT ログの順で同期し、成功後に UNDO を解放 |
| `transaction_rollback(&db)` | キャッシュと FSM を破棄し、既存ページを復元。追加分を切り詰め、管理情報を戻して同期 |

各 API は成功時 0、失敗時 -1。境界をまたぐ pin は禁止。pin が残ると処理を拒否するため、解除して再試行する。

```mermaid
stateDiagram-v2
    TX_IDLE --> TX_ACTIVE: BEGIN
    TX_ACTIVE --> TX_COMMITTING: DB 同期後に COMMIT 追記
    TX_COMMITTING --> TX_IDLE: COMMIT 同期成功
    TX_ACTIVE --> TX_FAILED: 更新や同期の失敗
    TX_ACTIVE --> TX_ABORTING: ROLLBACK
    TX_FAILED --> TX_ABORTING: ROLLBACK
    TX_ABORTING --> TX_ABORTING: I/O 失敗後に再試行
    TX_ABORTING --> TX_IDLE: END 同期成功
```

## 変更前のページはどこに残るか

- Buffer Manager の内部関数 `buffer_update` は、編集前に Transaction Manager にページを渡し、編集したコピーの REDO 登録後に Dirty を設定する。コピーの保存とページ解放の直接編集がこの経路を通る。`buffer_pin` と `buffer_load` は読み取り専用で UNDO を取得しない。
- Transaction Manager は動的配列を PageId で検索し、開始時に存在したページの最初の 4,096 バイトのコピーと対応する UNDO の LSN を保持する。
- 未確定ページも追い出せる（STEAL）。再取得・再利用後も同じ PageId のコピーを上書きしない。ファイル末尾に追加したページは切り詰めで取り消す。
- ROLLBACK 後は次の挿入時に対象テーブルの FSM を再構築する。走査は開始し直し、取り消したテーブルや行のハンドルは使用しない。

## エラーと制約

- テーブル作成・行更新・ページ更新の失敗（重複キーを含む）や同期失敗後は COMMIT を拒否する。トランザクション全体を ROLLBACK する。復元中の I/O エラー時は UNDO を保持し、再試行できる。
- `database_sync` は書き戻しのみ。未確定のまま `database_close` すると ROLLBACK する。
- COMMIT 同期の結果が不明な場合は TX_COMMITTING に留まり、参照・更新・ROLLBACK を拒否する。database_close は再同期せずにハンドルを解放し、-1 を返す。再オープンで COMMIT が確認できれば利用を再開できる。

## ROLLBACK と補償ログ

補償ログ（CLR）は「取り消した結果」を記録する。例えばページを A → B → C と更新した場合、UNDO は変更前の A を保持する。ROLLBACK では A に戻したページに新しい PageLSN と CRC32C を設定し、CLR に保存する。

1. pin がなければキャッシュを破棄し、TX_ABORTING に移る。FSM を無効化し、ABORT を追記する。
2. UNDO 配列を末尾から処理する。対応する UNDO の LSN と復元ページを CLR に記録し、そこまで WAL を同期する。通常の更新経路を通さずにページを書き戻す。
3. BEGIN の LSN と開始時の管理情報を CLR_META に記録・同期する。追加ページを切り詰め、管理情報を戻す。ヘッダーの LSN には CLR_META の LSN を使う。
4. DB を同期し、END を追記・同期して TX_IDLE に戻る。

失敗時は同じ DB ハンドルで `transaction_rollback` を再実行する。ページの書き込みに成功してから UNDO の残り件数を減らす。追記済みの CLR は LSN を保持して再利用し、END の同期だけが失敗した場合は同期だけを再試行する。再起動時には [Recovery Manager](recovery_manager.md) が未処理の UNDO を再構成する。

[補償ログと再試行のテスト](../../tests/storage/test_clr.c)
