# Transaction Manager

[公開 API](../../include/storage/transaction_manager.h) · [実装](../../src/storage/transaction/transaction_manager.c) · [テスト](../../tests/storage/test_transaction.c)

1 つの Database で同時に開始できるトランザクションは 1 つ。明示的に BEGIN した範囲で、行操作とテーブル作成をまとめて取り消せる。BEGIN 外の操作は従来どおり。

| 呼び出し | 処理 |
| --- | --- |
| `transaction_begin(&db)` | 先行する変更を同期し、ページ数、カタログ先頭、空きページ先頭、次のテーブル ID を退避 |
| `transaction_commit(&db)` | 全変更ページとヘッダーを同期（FORCE）し、成功後に UNDO を解放 |
| `transaction_rollback(&db)` | キャッシュと FSM を破棄し、既存ページを復元。追加分を切り詰め、管理情報を戻して同期 |

各 API は成功時 0、失敗時 -1。境界をまたぐ pin は禁止。pin が残ると処理を拒否するため、解除して再試行する。

```mermaid
stateDiagram-v2
    TX_IDLE --> TX_ACTIVE: BEGIN
    TX_ACTIVE --> TX_IDLE: COMMIT 成功
    TX_ACTIVE --> TX_FAILED: 更新や同期の失敗
    TX_ACTIVE --> TX_IDLE: ROLLBACK 成功
    TX_FAILED --> TX_IDLE: ROLLBACK 成功
```

## 変更前のページはどこに残るか

- Buffer Manager は書き換え可能な `buffer_pin` を返す前に、ページを Transaction Manager に渡す。`buffer_store` とページ解放もこの経路を通る。読み取り専用の `buffer_load` は記録しない。
- Transaction Manager は動的配列を PageId で検索し、開始時に存在したページの最初の 4,096 バイトのコピーを 1 枚だけ保持する。ピン取得後に変更しなくてもコピーを保持する場合がある。
- 未確定ページも追い出せる（STEAL）。再取得・再利用後も同じ PageId のコピーを上書きしない。ファイル末尾に追加したページは切り詰めで取り消す。
- ROLLBACK 後は次の挿入時に対象テーブルの FSM を再構築する。走査は開始し直し、取り消したテーブルや行のハンドルは使用しない。

## エラーと制約

- 行更新 API の失敗（重複キーを含む）や同期失敗後は COMMIT を拒否する。トランザクション全体を ROLLBACK する。復元中の I/O エラー時は UNDO を保持し、再試行できる。
- `database_sync` は書き戻しのみ。未確定のまま `database_close` すると ROLLBACK する。
- UNDO はメモリ上だけに存在する。異常終了時は未確定の変更がファイルに残り得る。WAL、障害復旧、REDO、SAVEPOINT は未対応。
