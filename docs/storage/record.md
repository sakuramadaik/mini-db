# Record Manager

[アーキテクチャ概要](../architecture.md) · [公開ヘッダー](../../include/storage/record_manager.h) · [実装](../../src/storage/record/record_manager.c) · [基本操作のテスト](../../tests/storage/test_storage.c)

## 1. 目的・責務

Record Manager は、テーブルに対する行の追加・検索・取得・更新・削除の窓口となる。
主キーから正しい行を取得できるように、**ヒープに格納した行と、索引が指す保存位置**を対応させる。

例えば、主キー 100 の行が更新によって別のページに移動した場合、格納先を選ぶのは Heap Manager、新しい保存位置に索引を付け替えるよう依頼するのは Record Manager である。

## 2. 関連コンポーネント

| 直接呼び出す相手 | 依頼する処理 |
| --- | --- |
| [Catalog Manager](../../src/storage/catalog/catalog_manager.c) | テーブル定義と管理情報を取得し、変更後のヒープの先頭・末尾や索引のルートをカタログに反映する |
| [Schema / Tuple](../../src/storage/record/tuple.c) | 主キー列の特定、列の値の検証、保存用のバイト列への変換を行う |
| [Heap Manager](../../src/storage/heap/heap_manager.c) | テーブル内の格納先を選び、行を追加・取得・置換・削除する |
| [B+ ツリー](../../src/storage/index/bptree.c) | 主キーと保存位置の対応を検索・登録・変更・削除する |

ページ内の配置は [Page Manager](page.md)、キャッシュは [Buffer Manager](../../src/storage/buffer/buffer_manager.c)、
ファイル入出力は [Disk Manager](disk_manager.md) が担当する。`table_*` 関数はこれらを直接呼び出さない。

## 3. データ構造

専用の `RecordManager` 構造体は持たない。各操作で呼び出し側から `Table` を受け取り、`catalog_info` でその時点の `TableInfo` を取得する。

| 型 | 何を表すか |
| --- | --- |
| `Table` | 操作対象のテーブル。開いている DB へのポインタとカタログのページ ID を持つ |
| `TableInfo` | テーブル ID、名前、スキーマ、ヒープの先頭・末尾ページ ID、索引のルートページ ID のコピー |
| `Value[]` | スキーマの列順に並べた、型と NULL の情報を含む値の配列 |
| `Tuple` | 1 行を保存用に変換したバイト列とその長さ |
| `RecordId` | 行の物理的な保存位置。ページ番号とページ内のスロット番号の組 |

## 4. 公開 API

以下では、`database_create_table` または `database_open_table` で取得したテーブルを `t` とする。

| 呼び出し例 | 動作 |
| --- | --- |
| `table_insert(t, values, count, &rid)` | 1 行を追加し、保存位置を `rid` に返す |
| `table_find(t, key, &rid)` | 主キーに対応する保存位置を `rid` に返す |
| `table_read(t, rid, &row)` | 指定位置の行を `Tuple` として `row` にコピーする |
| `table_update(t, key, values, count)` | 主キーで行を特定し、行全体を置き換える |
| `table_delete(t, key)` | 主キーで行を特定し、索引の項目と行を削除する |
| `table_range(t, low, high, visit, ctx)` | 両端を含む主キー範囲を昇順に走査し、各項目について `visit(key, rid, ctx)` を呼ぶ |

### 戻り値

| 定数 | 意味 |
| --- | --- |
| `RECORD_OK` (0) | 正常終了。範囲検索で該当行が 0 件の場合も含む |
| `RECORD_ERROR` (-1) | 型や列数の不一致、無効な保存位置、入出力失敗など |
| `RECORD_NOT_FOUND` (1) | 検索・更新・削除の対象となる主キーが見つからない |
| `RECORD_DUPLICATE` (2) | 追加する主キーが既に存在する |

`table_range` は例外として、`visit` が非ゼロを返すと走査を中断し、その値をそのまま返す。走査中はテーブルを変更しない。

## 5. 処理フロー

### 5.1 追加（table_insert）

1. `tuple_encode` で列数・型・NULL の可否などを検証し、値の配列を `Tuple` に変換する。
2. `schema_key` で主キー列を特定し、`index_find` で重複を確認する。登録済みなら追加せずに終了する。
3. `heap_insert` で行を格納し、割り当てられた `RecordId` を受け取る。
4. `index_insert` で主キーと `RecordId` の組を登録する。
5. `catalog_save` で更新後の管理情報をカタログに反映する。

### 5.2 主キー検索・取得（table_find / table_read）

主キー 100 の行がページ 5 のスロット 2 にある場合、呼び出し側は次の順で列の値を取り出せる。

```text
主キー 100
    │ table_find → index_find
    ▼
RecordId { page_id = 5, slot_id = 2 }
    │ table_read → heap_read → page_get
    ▼
Tuple（1 行分のバイト列）
    │ tuple_decode（呼び出し側がスキーマを指定）
    ▼
Value[]（各列の値）
```

範囲検索でも `visit` が受け取るのは主キーと保存位置。キーだけで処理できる場合は、行本体の読み込みを省ける。

### 5.3 更新（table_update）

全列を `Tuple` に変換し、入力された主キーが検索キーと一致することを確認する。
`index_find` で元の保存位置を調べ、まず `heap_replace` で同じスロットへの置換を試みる。

```text
heap_replace の結果
├─  0  成功 → 保存位置が変わらないため、そのまま終了
├─ -1  エラー → 更新失敗
└─  1  容量不足 → 別の位置に移動
       1. heap_insert     新しい行を格納
       2. index_relocate  索引を新しい位置に変更
       3. heap_delete     元の行を削除
       4. catalog_save    管理情報を反映
```

ここでの `1` は Heap Manager が返す容量不足の通知。公開 API の `RECORD_NOT_FOUND` とは意味が異なる。

### 5.4 削除（table_delete）

1. `index_find` で削除対象の `RecordId` を取得する。
2. `index_remove` で主キーを索引から削除する。
3. `heap_delete` で行を削除する。ページが空になった場合は Heap Manager がページ間のリンクを更新し、ページを解放する。
4. `catalog_save` で管理情報を反映する。

## 6. 制約・注意事項

- 主キーは NULL を許可しない `TYPE_INT`（`uint32_t`）の 1 列。更新時も主キーを含む全列を指定し、主キーの値は変更できない。
- 更新で行が移動したり、削除したスロットが再利用されたりする。以前の `RecordId` を保持している場合は、主キーから再検索する。
- `table_*` の成功時点では変更がキャッシュに残ることがある。明示的な[トランザクション](transaction_manager.md) 中は `transaction_commit` で確定する。
- 索引の登録・付け替えに失敗すると、新しく格納した行の削除を試みる。明示的なトランザクション中は失敗時に ROLLBACK が必要。トランザクション外では一連の操作に原子性の保証はない。例えば削除時に索引の削除だけが成功すると、行が残っていても主キーから検索できなくなる。

## 7. 今後の改善点

- 行の移動前後で索引が正しい位置を指すことや、途中で書き込みに失敗した場合の状態をテストする。
- トランザクションを導入する際に、ヒープ・索引・カタログの変更をまとめて確定または取り消す仕組みを検討する。
