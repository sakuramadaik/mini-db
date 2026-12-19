# Buffer Manager

[全体構成](../architecture.md) · [公開ヘッダー](../../include/storage/buffer_manager.h) · [実装](../../src/storage/buffer/buffer_manager.c) · [テスト](../../tests/test_engine.c)

## 1. 目的・責務

Buffer Manager は DB ファイルのページをメモリに保持し、同じページを繰り返し読むときのファイル入出力を減らす。メモリ上で 1 ページを保持する枠を **フレーム** と呼ぶ。

- 使用中のフレームを追い出しから保護し、再利用するフレームを選ぶ。
- 変更済みで書き戻しが必要なページ（Dirty Page）を管理し、追い出し時や同期時に書き戻す。
- DB ファイル内のページを確保・解放し、解放済みページを再利用する。

## 2. 関連コンポーネント

| 呼び出し元 → 呼び出し先 | 処理 |
| --- | --- |
| Heap Manager・Catalog Manager・B+ツリー → Buffer Manager | ページの取得、変更の反映、確保などを依頼する |
| Buffer Manager → [Page Manager](page.md) | 確保・解放時に `page_init` でページを初期化する |
| Buffer Manager → [Disk Manager](disk_manager.md) | ページの読み書きやファイル末尾へのページ追加を依頼する |
| Disk Manager → Buffer Manager | `disk_sync` から `buffer_flush` を呼び、変更済みページを書き戻す |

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

`disk_open` で確保し、`DiskManager.pool` から参照する。`disk_close` で解放する。

| メンバ | 意味 |
| --- | --- |
| `frames` | `BufferFrame` の配列。現在は `BUFFER_FRAMES` = 16 |
| `hits` | 要求したページがキャッシュにあった回数 |
| `misses` | 有効範囲内のページ ID を要求し、キャッシュになかった回数。候補不足や読み込み失敗も含む |

ヒット率は、要求が 1 回以上あれば `hits / (hits + misses)` で求められる。C で計算する際は整数除算を避けるため、分子を `double` に変換する。実装では `hits + misses` をフレームの `used` の更新にも使う。

## 4. 公開 API

`d` は開いている DB の `DiskManager *`、`f` は取得した `BufferFrame *` を表す。

| 呼び出し例 | 動作 | 戻り値 |
| --- | --- | --- |
| `buffer_pin(d, id)` | ページを取得し、追い出しから保護する | 成功時はフレームへのポインタ、失敗時は `NULL` |
| `buffer_unpin(f, dirty)` | 保護を 1 回分解除し、変更の有無を通知する | なし |
| `buffer_flush(d)` | 変更済みページをまとめて書き戻す | 成功時 0、失敗時 -1 |
| `buffer_load(d, id, &page)` | キャッシュから呼び出し元の `page` にコピーする | 同上 |
| `buffer_store(d, &page)` | `page.h.id` に対応するフレームにコピーし、Dirty にする | 同上 |
| `buffer_new(d, type, owner, &page)` | 指定した種別と所有テーブル ID でページを確保し、初期化した内容を返す | 同上 |
| `buffer_free(d, id)` | ページの内容を初期化し、空きページリストに戻す | 同上 |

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

成功した pin 1 回につき unpin を 1 回行う。`pins` が 0 に戻ると追い出し候補になる。ページを変更した場合は `true` を渡す。

```text
操作                     pins   dirty
同じページを 2 回 pin       2    false
変更後に unpin(true)        1    true
参照後に unpin(false)       0    true
書き戻し成功                0    false
```

`f->dirty |= dirty` で変更を記録するため、後から `false` を渡しても以前の変更は書き戻し対象に残る。

### 5.3 書き戻し（buffer_flush）

全フレームを順に調べ、Dirty のページだけを `disk_write_page` で書き戻す。例えばページ 5、8、3、10 のうち 8 と 3 が Dirty なら、その 2 ページだけを書き込む。

成功したページは Dirty を解除し、キャッシュに残す。途中で失敗するとその時点で処理を終了し、失敗したページは Dirty のまま残る。OS への同期要求（`fsync`）は `disk_sync` が担当する。

### 5.4 コピーによる読み書き（buffer_load / buffer_store）

```text
buffer_load   フレーム内の Page ──コピー──▶ 呼び出し元の Page
buffer_store  フレーム内の Page ◀──コピー── 呼び出し元の Page
```

どちらも内部で pin し、コピー後に unpin する。`buffer_load` で得たコピーを編集しただけではキャッシュは変わらない。`buffer_store` が成功するとキャッシュが更新され、Dirty になる。

### 5.5 ページの確保（buffer_new）

1. 空きページリストの先頭を示す `d->free_head` を調べる。
2. 先頭 ID が 0 以外ならそのページを読み、`FREE_PAGE` であることを確認してリストから取り出す。0 なら `disk_allocate_page` でファイル末尾にページを追加する。
3. どちらの場合も `page_init` で初期化し、`type` と `owner` を設定して `buffer_store` で反映する。

### 5.6 ページの解放（buffer_free）

1. 対象を pin する。自分の取得分を含めて `pins != 1` の場合、または既に `FREE_PAGE` の場合は、今回の pin を解除して失敗する。
2. ページを初期化し、種別を `FREE_PAGE` に変更する。
3. 以前の先頭 ID をページの `next` に入れ、`free_head` を解放したページの ID に更新する。
4. `buffer_unpin(f, true)` で書き戻し対象にする。

```text
ページ 5 の解放前   free_head → 3 → 8 → 0
解放後              free_head → 5 → 3 → 8 → 0
次の確保後          free_head → 3 → 8 → 0   （5 を再利用）
```

## 6. 制約・注意事項

- **全フレームが使用中でもヒットは成功する。** ミスした場合は入れ替え先がないため、`buffer_pin` は待機せず `NULL` を返す。
- unpin 後は取得したポインタを使い続けない。同じフレームに別のページが読み込まれる可能性がある。
- pin が防ぐのは追い出し。`buffer_flush` は使用中でも Dirty なら書き戻す。pin に排他制御の機能はない。
- `buffer_free` は DB 内のページを再利用可能にする。ファイルサイズは縮小しない。呼び出し側は不要になったページだけを解放し、参照やリンクの整合性を管理する。

## 7. 今後の改善点

- ページの確保・解放と空きページリストの管理を Page Allocator に分離する案を検討する。
- 使用中のデータページに残る空き容量を管理する Free Space Manager を検討する。Heap Manager が挿入先を探す際に、候補ページを絞り込むために使う。
