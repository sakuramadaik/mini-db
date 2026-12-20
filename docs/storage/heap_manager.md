# Heap Manager

[全体構成](../architecture.md) · [公開ヘッダー](../../include/storage/heap_manager.h) · [実装](../../src/storage/heap/heap_manager.c) · [呼び出し元](../../src/storage/record/record_manager.c)

## 1. 目的・責務

Heap Manager は、**1 つのテーブルに属する複数のデータページ**を管理する。行の格納先を選び、保存位置を使って行を読み書きする。ページが足りなければ末尾につなぎ、空になれば切り離す。

ここでいうヒープは、行を主キー順に並べずに格納する領域を指す。主キーから行の位置を探すときは B+ツリーを使う。

## 2. 関連コンポーネント

### 2.1 1 行を追加するとき、誰が何を決めるか

| 担当 | 判断すること |
| --- | --- |
| [Record Manager](record.md) | この行を追加できるか。列の値を検証・変換し、主キーの重複を確認する。追加後は索引とカタログを更新する |
| Heap Manager | このテーブルのどのページに入れるか。候補を順に試し、必要ならページを追加する |
| [Page Manager](page.md) | 渡された 1 ページに収まるか。収まればスロットを選び、行のバイト列を配置する |
| [Buffer Manager](buffer_manager.md) | 指定ページをどのフレームで保持するか。ページのコピーを渡し、変更を受け取って書き戻しを管理する |

### 2.2 呼び出しの方向

```text
Record Manager
├─ Catalog Manager   テーブル情報の取得・保存
├─ B+ツリー          主キーと RecordId の対応を管理
└─ Heap Manager      Tuple の格納先を選び、RecordId を返す
   ├─ Buffer Manager ページを取得・反映
   ├─ Page Allocator ページを確保・解放
   ├─ FSM            空き容量を記録・検索
   └─ Page Manager   手元のページ内で行を操作
```

Heap Manager は Buffer Manager と Page Manager の両方を呼ぶ。例えば、手元のページに行を追加しても、その変更をキャッシュに反映するには別途 `buffer_store` が必要になる。

## 3. データ構造

| 型名 | Heap Manager での用途 |
| --- | --- |
| `TableInfo` | `id` でページの所有者を確認し、`first` と `last` でページ列の両端を管理する。`schema` と索引の `root` は直接使わない |
| `RecordId` | 行の物理的な保存位置。`page_id` でページを、`slot_id` でページ内の行を指定する |
| `Page` | 作業用のページ。`h.prev` と `h.next` で前後のページをたどる |
| `Tuple` | 1 行分のバイト列と長さ。Heap Manager は各列の意味を解釈しない |

例えば、テーブルのページが 2、5、8 の順につながっている場合、ページ番号が連続していなくても前後に移動できる。リンクの 0 は終端を表す。

```text
first = 2                     last = 8
    ↓                             ↓
[ページ 2]  ←→  [ページ 5]  ←→  [ページ 8]
 prev = 0       prev = 2       prev = 5
 next = 5       next = 8       next = 0
```

## 4. 公開 API

行操作の関数に `Database *d` とテーブル情報へのポインタ `m` を渡す。以下の例で `row` は `Tuple`、`rid` は `RecordId` を表す。

| 呼び出し例 | 入出力と動作 |
| --- | --- |
| `heap_insert(d, m, &row, &rid)` | 格納先を探して行を追加し、決まった位置を `rid` に返す |
| `heap_read(d, m, rid, &row)` | 指定位置の行を `row` にコピーする |
| `heap_replace(d, m, rid, &row)` | 同じページ・スロットで行の置き換えを試みる |
| `heap_delete(d, m, rid)` | 行を削除し、ページが空になればページ列から外して解放する |

- 共通の戻り値は成功時に `0`、ページ取得失敗や不正な操作などで `-1`。
- `heap_replace` だけは容量不足を `1` で呼び出し元に伝える。`heap_insert` は容量不足なら次の候補を試す。
- `heap_insert` と `heap_delete` はページ列の両端を変更することがあるため、書き換え可能な `TableInfo *` を受け取る。残りの 2 関数は `const TableInfo *` を受け取る。

`heap_cursor` と `heap_next_page` は全件走査と FSM の構築で共有する。先頭から順にページを取得し、所有者、種別、リンクを確認する。

## 5. 処理フロー

### 5.1 追加する（heap_insert）

主キー 100 の行を追加する例。Record Manager が行を `Tuple` に変換し、主キーの重複を確認した時点から追う。[FSM](foundation.md) を構築済みで、ページ 8 は満杯で、ページ 5 のスロット 2 に格納できたとする。

```text
Record Manager → heap_insert に Tuple を渡す
    │
    ├─ Heap Manager    FSM に問い合わせてページ 5 を選ぶ
    ├─ Buffer Manager  buffer_load でページ 5 をコピー
    ├─ Page Manager    page_add → 0（スロット 2 に追加）
    ├─ Buffer Manager  buffer_store でページ 5 を反映
    │
    ├─ Heap Manager    FSM にページ 5 の空き容量を反映
    └─ Heap Manager    RecordId {5, 2} を出力して成功を返す

Record Manager → 索引に 100 → {5, 2} を登録し、カタログを更新
```

**どの既存ページにも収まらない場合**は、`page_allocate` でデータページを確保する。ページ 11 を受け取った場合の変更は次のとおり。

1. 新しいページ 11 に行を格納し、`prev = 8`、`next = 0` の状態でキャッシュに反映する。
2. 旧末尾のページ 8 の `next` を 11 に変更して反映する。
3. `m->last` を 11 に更新する。`m->first` は 2 のまま。

空のテーブルなら旧末尾は存在しない。最初のページ ID を `first` と `last` の両方に設定する。

### 5.2 取得する（heap_read）

主キー 100 から位置を探すのは Record Manager が呼ぶ `index_find` の役割。取得済みの `RecordId {5, 2}` があれば、Heap Manager は先頭からページを走査せずに読み出せる。

1. 内部関数 `load` が `buffer_load` でページ 5 を取得し、所有テーブルとページ種別を確認する。
2. `page_get` がスロット 2 を参照し、長さと行データを出力先の `Tuple` にコピーする。

### 5.3 更新する（heap_replace）

`page_replace` で同じ位置に収まれば、Heap Manager が `buffer_store` で反映する。索引が指す位置は変わらない。

容量不足なら元の行を残して `1` を返す。ここからは [Record Manager](record.md) が、別の位置への追加（`heap_insert`）、索引の付け替え（`index_relocate`）、元の行の削除（`heap_delete`）を順に指示する。移動には索引の更新も伴うため、この手順を `heap_replace` の外で管理している。

### 5.4 削除する（heap_delete）

`page_delete` で行を削除し、`page_get_record_count` で残りの行数を調べる。1 行でも残っていれば、変更したページをキャッシュに反映して終了する。

最後の行を削除した場合は、前後のリンクと必要な端点を更新してから `page_release` で空ページを再利用可能にする。各例は独立した操作とする。

| 空になったページ | 残るページの変更 | TableInfo の変更 |
| --- | --- | --- |
| 先頭の 2 | 5 の `prev = 0` | `first = 5` |
| 中間の 5 | 2 の `next = 8`、8 の `prev = 2` | なし |
| 末尾の 8 | 5 の `next = 0` | `last = 5` |
| 唯一のページ | なし | `first = last = 0` |

## 6. 制約・注意事項

- Heap Manager が更新する `TableInfo` は呼び出し元から渡されたコピー。カタログへの反映は Record Manager が `catalog_save` で行う。同期の順序は [Database Manager](foundation.md) が管理する。
- 内部関数 `load` は `owner == m->id` と `type == HEAP_PAGE` を確認する。ただし削除済みのスロットは再利用されるため、古い `RecordId` が同じ行を指す保証はない。
- リンク更新の途中で失敗したら [ROLLBACK](transaction_manager.md) でヒープ、索引、カタログをまとめて戻す。異常終了時は [起動時復旧](recovery_manager.md) が未確定分を取り消す。

## 7. 今後の改善点

- FSM の初回構築コストを計測する。
- ページ列の両端や中間での削除について、前後のリンクと再オープン後の状態を自動テストで確認する。
