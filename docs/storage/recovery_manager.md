# Recovery Manager

[実装](../../src/storage/recovery/recovery_manager.c) · [異常終了テスト](../../tests/storage/test_recovery.c)

既存 DB の `database_open` 中に、最後に確定した状態を復元する。DB ヘッダーの CRC32C・形式と WAL の Database ID を先に確認する。ページ追加の途中で停止すると実サイズとヘッダーのページ数がずれるため、両者の一致は復旧後に検査する。

```mermaid
flowchart TD
    A[WAL の検証と Analysis] --> B[REDO でページと管理情報を復元]
    B --> C{未完了 TX があるか}
    C -->|はい| D[UNDO を再開し CLR と END を記録]
    C -->|いいえ| F[実サイズを確認]
    D --> F
    F --> G[Checkpoint]
```

## 1. Analysis

[Log Manager](log_manager.md) が有効な末尾、最新の Checkpoint、TX 状態を特定する。WAL 全体の検証時に最後の CHECKPOINT 直後と、その時点の最新管理情報の位置を控える。通常の復旧解析はこの基準点から開始する。BEGIN 時の管理情報と既存ページの UNDO を保持し、COMMIT で破棄する。CLR の参照先が最新の未処理 UNDO と一致し、復元内容も正しければ、その UNDO を除く。

## 2. REDO

ページ単位の完全なイメージを使う。ログ順に ALLOC_PAGE、REDO、CLR を追い、ページごとに最後のイメージの位置を残す。CLR_META で縮小した範囲は対象から外し、同じ ID を再割り当てすると記録を初期化する。

正常なページは PageLSN と CRC32C が一致すれば書き込みを省略する。欠落・部分書き込み・CRC 不一致の場合はディスク上の PageLSN を使わない。必要なイメージを LSN 順に書き戻す。未確定の変更もここでは対象になる。

## 3. UNDO

未完了 TX があれば [ROLLBACK](transaction_manager.md) を再開する。例えば 2 ページを更新し、2 枚目の CLR 同期直後に停止した場合、REDO で 2 枚目を復元し、UNDO では 1 枚目だけを取り消す。復旧中に再停止しても同じ判定を行う。

## 制約

- DB ヘッダーを信頼できない場合、必要な WAL がない場合、WAL で説明できない新しい PageLSN などがある場合は起動を拒否する。
- CLR_META を伴わない旧形式の取消完了履歴は受け付けない。DB と WAL は対で保管する。
- 全履歴を走査するため、起動時間は WAL の長さに依存する。主なメモリ使用量は最大ページ数と単一 TX の UNDO 件数に比例する。
- [Checkpoint](checkpoint_manager.md) より前の破損ページを直すため、必要に応じて全履歴を再解析する。

## 再停止を追う例

[復旧テスト](../../tests/storage/test_recovery.c) の `crash(UNDO_SYNC)` では、CLR を同期してから復元ページを書き込むまでの間に停止する。次の起動で CLR を REDO し、未処理の別ページで再び停止する。最後の `verify` で主キー検索と走査件数を照合する。[ほかの停止位置と検証範囲](../implementation/storage_v2_faults.md)
