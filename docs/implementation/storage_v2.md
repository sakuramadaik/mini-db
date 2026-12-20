# ストレージエンジン v2 実装計画

[現行アーキテクチャ](../architecture.md) · [現行のトランザクション管理](../storage/transaction_manager.md) · [作業ガイド](../../AGENTS.md)

**目標**　COMMIT 成功後の更新を障害後も保持し、未確定の更新を取り消す。復旧中に再び停止しても同じ確定状態に戻せるようにする。

計画作成時点（`f9aa688`）では、UNDO はメモリ上にあり、COMMIT 時に全変更ページを同期する。以下は v2 の実装予定。Phase 6 までは FORCE を維持する。

## 進め方

番号順に 1 フェーズずつ実装する。完了条件を確認したら、該当するチェック欄と進捗表を更新し、検証結果と残課題を報告する。

> 指示例　`docs/implementation/storage_v2.md` に従い、Phase 1 のみ実装してください。完了条件を検証し、計画書の進捗を更新して work にコミット・プッシュしてください。

| 順序 | 対象 | 状態 |
| --- | --- | --- |
| 1 | [DB ファイル形式 v2](../storage/file_format.md) | 完了 |
| 2 | [明示的トランザクション](../storage/transaction_manager.md) | 完了 |
| 3 | [Log Manager](../storage/log_manager.md) | 完了 |
| 4 | [UNDO・REDO の記録と WAL 制御](../../tests/storage/test_wal.c) | 完了 |
| 5 | ROLLBACK と補償ログ（CLR） | 完了 |
| 6 | [Recovery Manager](../storage/recovery_manager.md) | 完了 |
| 7 | [Checkpoint Manager と NO-FORCE](../storage/checkpoint_manager.md) | 完了 |
| 8 | [障害試験と設計書整備](storage_v2_faults.md) | 完了 |

各フェーズで既存テストを仕様に合わせて更新し、新しいテストを追加する。通常ビルド、全テスト、AddressSanitizer・UndefinedBehaviorSanitizer で検証する。関連文書も更新し、コミット・プッシュは依頼がある場合に行う。

## 最終方針

| 項目 | 採用する方式 |
| --- | --- |
| 範囲 | C11 のストレージ層。CLI・Parser・Executor は変更しない |
| 実行モデル | 単一プロセス、単一スレッド、同時に 1 トランザクション。ネスト、SAVEPOINT、同時実行制御は対象外 |
| 更新 | 明示的 BEGIN 必須。Auto Commit なし。IDLE でも参照可能 |
| DB 形式 | v2 専用。4,096 バイト固定ページ。v1 は書き換えずに拒否 |
| 識別と検証 | DB と WAL は共通の Database ID で対応付ける。ページ、ファイルヘッダー、ログに CRC32C |
| ログ | ページ単位の物理 WAL。別ファイル `<DBファイル名>.wal` に可変長レコードを追記。共通バッファは初期 64 KiB |
| 採番 | LSN と Transaction ID はそれぞれ 64 bit 連番。起動時に WAL を順次解析し、次の番号を決定 |
| UNDO | 既存ページの初回変更前のイメージを TX ごとに 1 回保存。Transaction Manager が動的配列で管理 |
| REDO | 変更ごとに更新後のページ全体を記録。UNDO とは別レコード |
| STEAL | 未確定ページも追い出せる。物理書き込み前に必要なログを永続化する |
| NO-FORCE | COMMIT 記録まで WAL を同期して成功を返す。変更ページはキャッシュに残せる |
| 復旧 | ARIES を参考に Analysis → REDO → UNDO。CLR は REDO 対象、UNDO 対象外 |
| Checkpoint | 独立モジュール。TX のない時に更新を止めて全変更を同期する。完了後もログは全履歴を保持 |
| 対象障害 | プロセス異常終了、OS クラッシュ、電源断を想定。復旧不能な破損では起動を拒否。媒体喪失は対象外 |

### LSN で判断すること

| 情報 | 用途 |
| --- | --- |
| NextLSN | 次のログ番号。可変長のため物理オフセットは別に管理する |
| WrittenLSN / DurableLSN | OS に書き込んだ範囲と、`fsync` が成功した範囲を区別する |
| PageLSN | ページに適用した最新の変更ログ番号。正常なページへの REDO は `PageLSN < 対象LSN` の場合に行う |
| CheckpointLSN | 最新の有効な CHECKPOINT の位置。以降の更新を復旧対象にする |

## Phase 1　DB ファイル形式 v2

Disk Manager と Page Manager で保存形式を定義する。ページに PageLSN と CRC32C、ファイルヘッダーに Database ID、管理情報の LSN、CRC32C を追加する。固定幅整数、バイト順、各フィールドの位置、チェックサムの計算範囲を明記する。WAL はまだ接続しない。

- [x] v2 を作成・再オープンでき、v1 は内容を変えずに拒否する。
- [x] CRC32C の既知値（ASCII `123456789` で `0xe3069283`）を確認し、ページとヘッダーの破損を検知する。
- [x] 4,096 バイトを維持し、Tuple の最大長、Catalog、Heap、B+ツリーの格納上限と境界値テストを更新する。

## Phase 2　明示的トランザクション

Transaction Manager に TX ID を追加する。Buffer Manager のコピー更新と直接更新の両方で変更前後を取得できるようにする。初期化や復旧の内部操作と利用者の更新を区別する。

- [x] IDLE では参照のみ許可し、テーブル作成・INSERT・UPDATE・DELETE を変更前に拒否する。二重 BEGIN を拒否する。
- [x] ACTIVE 中の更新失敗は FAILED に遷移し、COMMIT を拒否する。ROLLBACK で元に戻る。
- [x] 既存テストを明示的 BEGIN に移行し、ページ解放・再利用を含む更新経路と読み取り経路を検証する。

[Phase 2 の検証例](../../tests/storage/test_explicit_tx.c)。TX ID は現在のオープン期間内で連番。Phase 3 では WAL 単体で採番を復元し、Phase 4 で DB 更新と接続する。

## Phase 3　Log Manager

ログの追記、指定 LSN までの同期、読み込み、順次走査を単体で実装する。WAL ヘッダーには識別子、バージョン、Database ID、ページサイズ、CRC32C を格納する。各レコードは全長、種別、LSN、TX ID、同じ TX の PrevLSN、対象ページ ID、CRC32C を含む固定長ヘッダーと可変長のデータ領域で構成する。

| 種別 | 記録内容 |
| --- | --- |
| BEGIN | 開始時のページ数、カタログ先頭、空きリスト先頭、次のテーブル ID |
| UNDO / REDO | それぞれ変更前・変更後のページイメージ |
| ALLOC_PAGE / META_UPDATE | ファイル拡張、ページの初期状態、管理情報の更新 |
| COMMIT | 確定記録 |
| ABORT / END | 取消開始・取消完了 |
| CLR / CLR_META | 取消結果と対応する UNDO または BEGIN の LSN |
| CHECKPOINT | 同期済みの復旧基準点 |

- [x] 64 KiB を超える連続追記、再読込、指定 LSN までの同期、再起動時の採番を検証する。
- [x] 長さ、LSN の連続性、CRC32C、Database ID を検証する。別 DB の WAL や必要な WAL の欠落を拒否する。
- [x] 未完の末尾と安全に判定できる場合だけ有効な境界まで切り詰める。途中の破損や判断不能な異常を黙って捨てない。

## Phase 4　UNDO・REDO の記録と WAL 制御

BEGIN 時に管理情報を記録する。Buffer Manager は初回の変更前と各変更後にログを登録し、Transaction Manager は UNDO の LSN を保持する。REDO の LSN を更新後のページに設定する。ログ登録に失敗した変更は書き戻さない。

- [x] 同一ページの 3 回更新で UNDO が 1 件、REDO が 3 件になる。追い出し・再取得後も UNDO は重複しない。
- [x] 追い出しと一括 flush の両方で、必要な LSN まで WAL を同期してからデータを書く。同期失敗時は書き戻しを中止する。
- [x] ファイル拡張、管理情報更新、解放・再利用も対象にする。物理サイズ変更の前に復旧用ログを永続化する。
- [x] 暫定 FORCE では更新ログ同期 → DB 同期 → COMMIT 記録の同期の順で確定する。COMMITTING 中に永続化結果が不明になったら通常操作を停止し、再オープンで判定する。

## Phase 5　ROLLBACK と補償ログ（CLR）

ABORTING に遷移して ABORT を記録し、UNDO 配列を逆順に処理する。復元専用経路で通常の UNDO・REDO の再生成を防ぐ。

- [x] 復元前に CLR を記録し、復元ページの PageLSN を CLR の LSN に設定する。書き戻し前に CLR を永続化する。
- [x] CLR_META を永続化してからファイルサイズと管理情報を戻す。不要なキャッシュを破棄し、FSM を無効化する。
- [x] 取消完了時に END まで永続化する。途中失敗時は再試行でき、同じ変更を二重に取り消さない。
- [x] 行、索引、カタログ、空きリストを開始時点と比較する。PageLSN と CRC32C は新しい値の妥当性を検証する。

[補償ログと再試行の検証](../../tests/storage/test_clr.c) · [開始時点との比較](../../tests/storage/test_transaction.c)

## Phase 6　Recovery Manager

Database Manager は物理オープン後に DB と WAL の対応を確認し、通常のファイルサイズ整合性検査や利用開始に先立って復旧する。識別情報を信頼できない場合は起動を拒否する。

1. **Analysis** で有効なログ末尾、最新 Checkpoint、TX の確定状態、CLR による取消済み操作を特定する。
2. **REDO** で未確定分を含む履歴と CLR を LSN 順に再現する。破損ページの PageLSN は信用せず、再利用・拡張・縮小を考慮して完全なイメージから復元する。
3. **UNDO** で未確定 TX の未取消分を逆順に戻す。復旧中も CLR と END を記録する。

- [x] 確定済みの変更が残り、未確定の変更は消える。ROLLBACK 途中と復旧途中の再停止からも同じ結果になる。
- [x] ファイルサイズやヘッダーの不一致、ページ再利用、索引分割・結合を検証する。安全に復元できない場合は利用を開始しない。

[異常終了テスト](../../tests/storage/test_recovery.c) で REDO 書き込み後、CLR・CLR_META 同期後の再停止を検証する。

## Phase 7　Checkpoint Manager と NO-FORCE

独立した `checkpoint_execute` を IDLE 時にのみ許可する。明示要求、正常終了、障害復旧完了時に実行する。正常終了時に未確定 TX があれば先に ROLLBACK する。

- [x] WAL 同期 → 全 Dirty ページと管理情報の書き戻し → DB の fsync → CHECKPOINT 追記・同期の順を守る。
- [x] 完了前に停止した場合は前回の有効な基準点から復旧する。履歴は破棄しない。初回 Checkpoint 前は WAL 先頭から復旧する。
- [x] BEGIN・COMMIT 時の全ページ同期を廃止する。COMMIT 記録までの WAL 同期に成功してから確定を返す。
- [x] 複数 TX が同じページを変更し、未反映の確定データがある状態で次の TX を取り消しても確定結果を失わない。

[Checkpoint の停止・再起動テスト](../../tests/storage/test_checkpoint.c) で初回同期前の停止、DB 同期直後の停止、確定済み Dirty ページの保持を検証する。

## Phase 8　障害試験と設計書整備

[試験結果・再現方法・未検証の条件](storage_v2_faults.md)

子プロセスの強制終了と I/O 障害注入を併用する。正常な close を通さず再起動し、行データ、主キー検索、全件走査、管理情報、実ファイルサイズを照合する。

| 停止・故障箇所 | 期待結果 |
| --- | --- |
| BEGIN 直後、行の追加・変更・削除、キャッシュ追い出し後 | 開始前の確定状態に戻る |
| テーブル作成、ページ追加・再利用、B+ツリー分割・結合 | カタログ・索引・空きリストの整合性を保つ |
| COMMIT 成功直後、DB ページの書き戻し前 | WAL から確定データを再現する |
| ROLLBACK 中、CLR 同期直後、REDO・UNDO 中の再停止 | 再起動を繰り返しても同じ結果になる |
| Checkpoint の各同期境界 | 最新の有効な基準点から復旧する |
| WAL・ページの部分書き込み、CRC 不正、別 DB の WAL | 安全に復元できる場合だけ起動する |
| WAL 書き込み・fsync 失敗 | 未保護ページの書き出しや誤った成功応答を防ぐ |

- [x] 上記の障害試験、通常テスト、サニタイザー検証の結果と未検証の障害条件を記録する。
- [x] アーキテクチャ、機能一覧、既存設計書を更新する。Log・Recovery・Checkpoint の各 Manager と WAL・DB ファイル形式の文書を整備し、学習用の空欄は維持する。
