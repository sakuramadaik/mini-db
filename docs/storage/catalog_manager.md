# Catalog Manager

[進捗表](../progress.md) · [公開 API](../../include/storage/catalog_manager.h) · [Catalog](../../src/storage/catalog/catalog_manager.c) · [テスト](../../tests/test_engine.c)

## 1. 目的・責務

テーブルごとに 1 枚のカタログページを使い、テーブル名、スキーマ、ヒープと索引の起点を管理する。
テーブル名から該当ページを探し、以降の操作で使える `Table` を呼び出し元に返す。

## 2. 関連コンポーネント

```mermaid
flowchart TD
    D["Database"] --> C["Catalog"]
    R["Record"] --> C["Catalog"]
    S["Scan"] --> C["Catalog"]
    C["Catalog"] --> A["Allocator"]
    C["Catalog"] --> B["Buffer"]
    C["Catalog"] --> M["Schema"]
    C["Catalog"] --> T["Transaction"]
```

## 3. データ構造

`Table` は「どの DB の、どのカタログページか」を示す。`TableInfo` はそのページから読み取ったテーブル情報のコピー。

| メンバ | 型 | 役割 |
| --- | --- | --- |
| `Table.db` | `Database *` | 開いている DB への参照。バッファの選択やトランザクション状態の確認に使う |
| `Table.catalog_id` | `PageId` | このテーブルのカタログページ番号。名前での再探索を省ける |
| `TableInfo.id` | `uint32_t` | テーブル ID。カタログページのヘッダーの `owner` と照合する |
| `TableInfo.name` | `char[NAME_BYTES]` | テーブル名 |
| `TableInfo.schema` | `Schema` | カラム名、型、主キーなどの定義 |
| `TableInfo.first` | `PageId` | ヒープの先頭ページ |
| `TableInfo.last` | `PageId` | ヒープの末尾ページ |
| `TableInfo.root` | `PageId` | B+ ツリーのルートページ |

`catalog_id` はページの所在、`id` はテーブルの識別に使う。作成時にはページを割り当て、テーブル ID は別途 `disk.next_table` から採番する。

## 4. 公開 API

| 宣言 | 処理概要 |
| --- | --- |
| `int catalog_create(Database *db, const char *name, const Schema *schema, Table *out)` | 名前の重複とスキーマを確認し、新しいカタログページを一覧の先頭に追加して `*out` に `Table` を返す |
| `int catalog_open(Database *db, const char *name, Table *out)` | 名前で探索し、見つかったら `*out` に `Table` を返す。該当なしは `RECORD_NOT_FOUND` |
| `int catalog_info(Table table, TableInfo *out)` | 指定ページの情報を `*out` にコピーし、ページ種別や所有者などを検証する |
| `int catalog_save(Table table, const TableInfo *info)` | ストレージ内部でヒープや索引の起点の変更をカタログページに反映する |

更新する `catalog_create` と `catalog_save` には実行中のトランザクション（`TX_ACTIVE`）が必要。

## 5. 設計上のポイント・疑問点

### Table が Database を参照する理由

ページ番号は DB ごとに割り当てる。たとえば 2 つの DB にそれぞれページ 4 があっても、
`t.db` で使うバッファを選び、`t.catalog_id` で読み込むページ番号を指定できる。

```c
// catalog_info 内の読み込み。t は値渡しされた Table
Page p;
if (buffer_load(&t.db->buffer, t.catalog_id, &p))
    return -1;
```

`Table` を値渡しすると、ポインタの値とページ番号がコピーされる。呼び出し元と関数内の `Table` は
同じ `Database` を参照する。関数を抜けて引数 `t` が消えても、DB は開いたままになる。

### Table と TableInfo の寿命はどう違うか

どちらも呼び出し元が用意する。たとえば次のようにローカル変数にすると、内側のブロックを抜けた時点で
`info` だけが寿命を迎える。両方を同じブロックで宣言すれば、寿命も同時に終わる。

```c
// db は開いている Database へのポインタ
Table orders;
if (database_open_table(db, "orders", &orders) != RECORD_OK)
    return -1;
{
    TableInfo info;
    if (catalog_info(orders, &info) != RECORD_OK)
        return -1;
    // ここで info.schema などを使う
}
// orders はまだ使える。必要なときに最新の情報を再取得できる
```

`catalog_info` 実行中のデータの流れを示す。矢印はコピーを表す。

```text
Buffer Manager のフレーム    catalog_info のローカル変数    呼び出し元の変数
[カタログページ] ──buffer_load──→ [Page p] ──decode──→ [TableInfo info]
                                 p.data の内容をコピー
```

- [buffer_load](../../src/storage/buffer/buffer_manager.c) はフレームのページを `p` にコピーする。キャッシュからページが追い出されても、取得済みの `info` は消えない。
- `info` は取得時点の値を持つ。その後に索引のルートが変わっても自動更新されない。
- 作成が確定したテーブルの `Table` は、同じ DB を開いている間はトランザクションをまたいで使える。DB を閉じた場合や、テーブル作成自体をロールバックした場合は、変数が残っていても使わない。

### 2 つのテーブルを順に作成した後、最初のテーブルをどう探すか

`users`、`orders` の順に作成すると、新しいページを先頭に追加するため、次の順でつながる。

```text
db->disk.catalog → orders のカタログ ──next──→ users のカタログ ──next──→ 0（終端）
```

[database_open_table](../../src/storage/database/database_manager.c) から呼ばれる `catalog_open` は、
先頭の `orders` と名前を比較し、一致しないので `p.h.next` をたどって `users` を見つける。
ページがキャッシュにあっても、名前で開くたびにこの比較は行う。取得済みの `Table` を使うと、
`catalog_info` は直接 `users` のページ番号を指定できる。

### TableInfo の変更を再オープン後にも残すには

手元のコピーだけを書き換えても、COMMIT の対象にはならない。
たとえば [Record Manager](../../src/storage/record/record_manager.c) は INSERT で次の順に処理する。

1. 呼び出し元が BEGIN し、`table_insert` を呼ぶ。
2. `catalog_info` で取得した `TableInfo` の `last` や `root` が、ヒープへの追加や索引の分割に伴って必要に応じて変わる。
3. `catalog_save` が変更後の情報をページにコピーし、`buffer_store` で反映する。
4. 処理成功後に呼び出し元が COMMIT して変更を確定する。WAL が永続化されるため、DB ファイルへのページの書き戻しは後でもよい。
