# Buffer Manager

[全体構成](../architecture.md) · [公開ヘッダー](../../include/storage/buffer_manager.h) · [実装](../../src/storage/buffer/buffer_manager.c) · [テスト](../../tests/test_engine.c)

## 1. 目的・責務

Buffer Manager は DB ファイルのページをメモリに保持し、同じページを繰り返し読むときのファイル入出力を減らす。メモリ上で 1 ページを保持する枠を **フレーム** と呼ぶ。

- 使用中のフレームを追い出しから保護し、再利用するフレームを選ぶ。
- 変更済みで書き戻しが必要なページ（Dirty Page）を管理し、追い出し時や同期時に書き戻す。

## 2. 関連コンポーネント

| 呼び出し元 → 呼び出し先 | 処理 |
| --- | --- |
| Heap Manager・Catalog Manager・B+ツリー → Buffer Manager | ページの取得、変更の反映などを依頼する |
| Buffer Manager → [Disk Manager](disk_manager.md) | ページの読み書きを依頼する |
| [Database Manager](foundation.md) → Buffer Manager | `database_sync` から `buffer_flush` を呼び、変更済みページを書き戻す |

例えば行の追加時は、Heap Manager が `buffer_load` でページを取得し、Page Manager の `page_add` でそのコピーを変更してから、`buffer_store` でキャッシュに反映する。

## 3. データ構造

### 3.1 BufferFrame（1 ページの管理情報）

| メンバ | 意味 |
| --- | --- |
| `page` | キャッシュ中のページ本体 |
| `used` | 最後に pin したときのアクセス順を表す数値。小さいほど古い |
| `pins` | 成功した pin のうち、まだ unpin していない回数。0 のときだけ追い出せる |
| `dirty` | `true` ならファイルへの書き戻しが必要 |

### 3.2 BufferManager（DB ファイルごとのキャッシュ）

`Database` が実体を保持する。`database_open` で `db.buffer.disk` を `&db.disk` に設定し、`database_close` で参照を外す。

| メンバ | 意味 |
| --- | --- |
| `disk` | 物理入出力を依頼する Disk Manager へのポインタ |
| `log` | IDLE 中も書き戻し時の WAL 同期に使う Log Manager への参照 |
| `transaction` | [Transaction Manager](transaction_manager.md) への参照。フレームを更新する前に UNDO を登録する |
| `frames` | `BufferFrame` の配列。現在は `BUFFER_FRAMES` = 16 |
| `hits` | 要求したページがキャッシュにあった回数 |
| `misses` | 有効範囲内のページ ID を要求し、キャッシュになかった回数。候補不足や読み込み失敗も含む |

ヒット率は、要求が 1 回以上あれば `hits / (hits + misses)` で求められる。C で計算する際は整数除算を避けるため、分子を `double` に変換する。実装では `hits + misses` をフレームの `used` の更新にも使う。

## 4. 公開 API

`d` は開いている DB の `BufferManager *`、`f` は取得した `const BufferFrame *` を表す。

| 呼び出し例 | 動作 | 戻り値 |
| --- | --- | --- |
| `buffer_pin(d, id)` | ページを取得し、追い出しから保護する | 成功時はフレームへのポインタ、失敗時は `NULL` |
| `buffer_unpin(d, f)` | 読み取り用の保護を 1 回分解除する | なし |
| `buffer_flush(d)` | 変更済みページをまとめて書き戻す | 成功時 0、失敗時 -1 |
| `buffer_load(d, id, &page)` | キャッシュから呼び出し元の `page` にコピーする | 同上 |
| `buffer_store(d, &page)` | `page.h.id` に対応するフレームにコピーし、Dirty にする | 同上 |
| `buffer_has_pins(d)` | トランザクション境界で pin が残っているか調べる | 真偽値 |
| `buffer_can_replace(d)` | pin されていないフレームがあるか調べる | 真偽値 |

ページの確保・解放は [Page Allocator](foundation.md) が担当する。

## 5. 処理フロー

### 5.1 ページの取得と保護（buffer_pin）

```text
ページ ID を検査（0 または総ページ数以上なら NULL）
    ↓
フレームを走査
    ├─ ヒット → hits と pins を加算し、used を更新して返す
    └─ ミス   → misses を加算
                 ↓
             追い出せる候補がなければ NULL
                 ↓
             候補が Dirty なら書き戻す
                 ↓
             要求ページを読み込み、ページ ID を照合
                 ↓
             pins = 1、dirty = false、used = hits + misses で返す
```

走査中に `pins == 0` のフレームのうち `used` が最小のものを候補にする。未使用フレームは初期値が 0 なので優先される。使用済みの候補からは最後のアクセスが最も古いものを選ぶ（LRU）。書き戻し・読み込み・ID 照合の失敗時は `NULL` を返す。

例えば候補が次の 3 枠だけの場合、ページ 9 の読み込みにはフレーム 1 を使う。

| フレーム | ページ | used | pins | dirty | 判定 |
| --- | --- | ---: | ---: | --- | --- |
| 0 | 5 | 2 | 1 | false | 最も古いが使用中 |
| 1 | 8 | 4 | 0 | true | 追い出せる中で最も古い。ページ 8 を書き戻してから入れ替える |
| 2 | 3 | 7 | 0 | false | フレーム 1 より新しい |

ページ 8 は引き続き DB 内に存在し、再度要求すればファイルから読み込める。

### 5.2 保護の解除（buffer_unpin）

成功した pin 1 回につき同じ Buffer Manager で `buffer_unpin(d, f)` を 1 回行う。読み取りでは UNDO の追加や Dirty の変更は発生しない。`pins` が 0 に戻ると追い出しと更新が可能になる。

### 5.3 書き戻し（buffer_flush）

全フレームを順に調べ、Dirty のページだけを `file_write_frame` で書き戻し、フレームの CRC32C も更新する。例えばページ 5、8、3、10 のうち 8 と 3 が Dirty なら、その 2 ページだけを書き込む。

成功したページは Dirty を解除し、キャッシュに残す。途中で失敗するとその時点で処理を終了し、失敗したページは Dirty のまま残る。OS への同期要求（`fsync`）は `file_sync_db` が担当する。

### 5.4 コピーによる読み書き（buffer_load / buffer_store）

```text
buffer_load   フレーム内の Page ──コピー──▶ 呼び出し元の Page
buffer_store  フレーム内の Page ◀──コピー── 呼び出し元の Page
```

両方とも処理中は対象ページを pin する。更新は ACTIVE 中にのみ許可する。

```text
buffer_store（コピーの保存） ─┐
                             ├→ buffer_update → 初回 UNDO → コピーを編集 → REDO → Dirty 設定
page_release（解放） ─────┘
```

[内部 API](../../src/storage/buffer/buffer_update.h) は、読み取り中のページへの更新を拒否する。ROLLBACK 専用の `buffer_discard_transaction` は今回の追加ページ・変更ページ・UNDO 対象だけを破棄する。前の TX が確定した未反映の Dirty ページは保持する。

`buffer_load` で得たコピーを編集しただけではキャッシュは変わらない。`buffer_store` が成功するとキャッシュが更新され、Dirty になる。

追い出しと一括 flush は、PageLSN までの [WAL](log_manager.md) 同期に成功してからページを書き戻す。同期失敗時は Dirty のまま保持する。

## 6. 制約・注意事項

- **全フレームが使用中でもヒットは成功する。** ミスした場合は入れ替え先がないため、`buffer_pin` は待機せず `NULL` を返す。
- unpin 後は取得したポインタを使い続けない。同じフレームに別のページが読み込まれる可能性がある。
- pin 中は追い出しと同じページの編集を禁止する。`buffer_flush` は使用中でも Dirty なら書き戻す。pin に排他制御の機能はない。

## 7. 今後の改善点

- フレーム数を増やす場合はページ ID からフレームを検索するコストを計測する。
