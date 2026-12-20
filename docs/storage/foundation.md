# ストレージ基盤

[全体構成](../architecture.md) · [使用例とテスト](../../tests/storage/test_foundation.c)

## Database Manager

[公開 API](../../include/storage/database_manager.h) · [実装](../../src/storage/database/database_manager.c)

1. `database_open(&db, path)` でファイルを開く。空ファイルは初期化して WAL を新規作成する。既存 DB は対応する WAL が必須。
2. テーブル作成・行更新を行う場合は `transaction_begin(&db)` を実行する。`database_create_table(&db, name, &schema, &table)` または `database_open_table(&db, name, &table)` でテーブルを取得する。
3. [行操作](record.md)や全件走査を実行する。
4. 更新を確定するときは `transaction_commit(&db)`、更新の失敗時は `transaction_rollback(&db)` を呼ぶ。`database_sync(&db)` は WAL を同期後、変更ページ、ファイルヘッダーの順に書き出し、OS に同期を要求する。
5. `database_close(&db)` は未確定の [トランザクション](transaction_manager.md) を ROLLBACK した後に [Checkpoint](checkpoint_manager.md) を実行する。COMMITTING で同期結果が不明な場合は取り消さずに閉じ、再オープンで判定する。取り消しに失敗した場合は再試行できるよう DB を開いたまま返す。

[Database](../../include/storage/database.h) はディスク、Log Manager、キャッシュ、FSM、トランザクション管理情報を所有する。内部に自分のメンバへのポインタがあるため、開いている間はコピー・移動しない。ROLLBACK 後は走査を最初からやり直し、取り消したテーブルのハンドルは破棄する。キャッシュは `db.buffer.disk` から `db.disk` を参照する。Disk Manager はキャッシュや FSM への参照を持たない。[ファイル形式は v2](file_format.md) のみ対応。

## Page Allocator

[公開 API](../../include/storage/page_allocator.h) · [実装](../../src/storage/allocator/page_allocator.c)

ヒープ、カタログ、B+ツリーが ACTIVE 中に共通で利用する。

- `page_allocate`（旧 buffer_new）は空きページリストの先頭から再利用し、空なら ALLOC_PAGE と META_UPDATE を同期してファイルを拡張する。種別と所有者を設定しキャッシュに反映する。
- `page_release`（旧 buffer_free）は使用中や解放済みのページを拒否する。`buffer_update` でページを初期化し、成功後に FSM から除外して空きリストの先頭に戻す。呼び出し元で事前にリンクを外す。

## Table Scan

[公開 API](../../include/storage/table_scan.h) · [実装](../../src/storage/scan/table_scan.c)

ヒープの先頭から next をたどり、各ページの使用中スロットを番号順に読む。主キー順は保証しない。ページのコピーを保持するので呼び出しをまたいで pin を保持しない。

```c
int count_rows(Table table, size_t *count)
{
    TableScan scan;
    Tuple row;
    RecordId rid;
    if (table_scan_begin(table, &scan))
        return -1;
    *count = 0;
    int rc;
    while ((rc = table_scan_next(&scan, &row, &rid)) == SCAN_ROW)
        (*count)++;
    table_scan_end(&scan);
    return rc == SCAN_END ? 0 : -1;
}
```

途中で打ち切る場合も end を呼ぶ。走査中は対象テーブルを変更しない。スナップショットや並行更新には未対応。

## Free Space Manager

[公開 API](../../include/storage/free_space_manager.h) · [実装](../../src/storage/fsm/free_space_manager.c)

FSM はテーブルごとに、使用中の各ヒープページに追加できる行の最大サイズをメモリに記録する。

- 初回の heap_insert 時に Table Scan と同じページ走査処理で構築する。DB を開き直すと次の挿入時に再構築する。
- 空きスロットがあれば空き領域全体、なければ新規スロットの 4 バイトを差し引いた容量を使う。容量 0 のページは候補から外す。
- 128 バイト幅のバケットで候補を絞り、正確な容量を比較する。候補ページを読み、page_add で最終確認する。容量不足なら情報を修正して再探索する。
- 挿入・更新・削除で容量を更新する。変更後の FSM 更新が失敗したら対象テーブルのマップを破棄する。ヒープの変更は Heap Manager を経由する。

メモリ使用量は登録した最大ページ ID とテーブル数に応じて増える。同一バケットに候補が集中するとメモリ上の探索は線形になる。
