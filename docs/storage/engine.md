# ストレージエンジン v2

## 使い方

使用例は [Database Manager と全件走査](foundation.md) を参照。

`make test` で[基本操作のテスト](../../tests/storage/test_storage.c)と結合テストを実行する。各実行で一時ディレクトリを作成する。CLI からのテーブル操作は未接続。C からの使用例は [test_engine.c](../../tests/test_engine.c) にある。

1. `database_open` で空ファイルを初期化するか、既存の v2 ファイルを開く。同じファイルは同時に複数開かない。
2. 更新時は `transaction_begin` を実行する。テーブル作成も BEGIN が必要。`database_create_table` でテーブルを作成する。既存テーブルは `database_open_table` で取得し、`catalog_info` でスキーマを確認する。Table はファイルを閉じるまで有効。TableInfo は取得時点のコピー。
3. `table_insert` にスキーマ順の Value 配列を渡す。検索は `table_find` → `table_read` → `tuple_decode` の順で行う。復号後の文字列は Tuple 内を指す。
4. `table_update` は主キーを維持して行全体を更新する。行が移動する場合があるため、更新後は主キーで再検索する。削除した RecordId は再利用される。
5. `table_range` は閉区間を昇順に走査する。コールバック内でテーブルを変更しない。非ゼロの戻り値は呼び出し元にそのまま返る。
6. 更新成功時は `transaction_commit`、更新失敗時は `transaction_rollback` を呼ぶ。`database_sync` だけでは確定しない。通常の未確定 TX は終了時に取り消す。COMMIT 同期に失敗して TX_COMMITTING に留まった場合は、再オープンして確定状態を確認する。いずれも戻り値を確認する。

通常の成功は RECORD_OK (0)。検索対象なしは RECORD_NOT_FOUND、重複は RECORD_DUPLICATE、型違い・不正な入力・入出力失敗は RECORD_ERROR。v1 ファイルは変更せずに拒否する。

## データ形式と責務

| 担当 | 形式と不変条件 |
| --- | --- |
| WAL | COMMIT 成功時点で WAL は同期済み。DB ファイルとの同期境界は [Checkpoint](checkpoint_manager.md)。[障害試験](../implementation/storage_v2_faults.md) を参照。 |
| disk | 4096 バイト固定。ページ 0 は識別子、バージョン、ページサイズ、総ページ数、カタログ先頭、空きリスト先頭、次のテーブル ID。リンクの 0 は終端。 |
| buffer | DB ごとに 16 フレーム。最後の pin 時刻で LRU を決める。pin 中は追い出さず、更新成功時に内部で dirty を設定する。ヒット率は hits / (hits + misses)。通常のページ操作には buffer_load/store を使い、キャッシュ中のページに直接ディスク I/O を混在させない。 |
| catalog | テーブルごとに 1 ページ。単方向リストで接続する。名前は最大 63 バイト。最大 32 列。TYPE_INT (uint32_t) の非 NULL 主キーが 1 列必要。 |
| page / heap | 共通ヘッダー 40 バイトに PageLSN、CRC32C、ID、所有テーブル、前後リンク、種別、件数、空き境界を格納する。ヒープは双方向リスト。4 バイトのスロットはペイロード先頭からの位置と長さを持つ。長さ 0 は空き。行を末尾から詰め、削除・更新で再配置する。空ページは再利用する。 |
| tuple | 各列を 2 バイト長と値で格納する。長さ 0 は NULL。INT は 4 バイト、BIGINT は符号付き 8 バイト、BOOL は 1 バイト。VARCHAR の指定長は終端を除くバイト数。保存時には終端を含む。行全体は最大 4052 バイト。 |
| index | 主キーごとに葉に RecordId を格納する。内部ノードは子の最大キーとページ ID を保持する。上限 128 件、ルート以外は最低 64 件。挿入で分割、削除で隣接ノードと結合または再配分する。範囲検索には葉の next を使う。 |
| record | ヒープと索引を連動させ、変更後のルートとヒープ両端をカタログへ反映する。 |

## 拡張時の注意

- 型の追加時は schema.h、schema_key、tuple_encode/decode と往復テストを一緒に更新する。主キーの型を増やす場合は索引の比較・格納方法も変更する。
- [v2 の保存形式](file_format.md) はリトルエンディアン。永続構造の配置や索引の次数を変更する際は DB_VERSION と移行方法を見直す。旧ファイルは自動変換しない。
- 単一プロセス・単一スレッド用。[明示的トランザクション](transaction_manager.md) に対応。[Log Manager](log_manager.md) が更新を記録する。起動時に [Recovery Manager](recovery_manager.md) が WAL から復旧する。DB と WAL は対で保管する。
