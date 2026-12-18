# record manager


## 1. 目的・責務
レコードの管理を行う。レコードの追加/削除/捜索/更新などを担当する。



## 2. 関連コンポーネント
| コンポーネント名 | 役割 |
| --- | --- |
| catalog manager | テーブルのメタ情報を扱う|
| page manager | pageID,slotIDを扱う|
| heap manager | メモリの書き込み、読み込み|
| disk manager | ファイルへの書き込み？|
| index manager | レコードの捜索、インデックスの更新|

## 3. データ構造
特に構造体を持たない


## 4. 公開 API

int table_insert(Table table, const Value *values, size_t count, RecordId *out);
・レコード挿入
int table_find(Table table, uint32_t key, RecordId *out);
・主キー検索
int table_read(Table table, RecordId rid, Tuple *out);
・レコードの取得
int table_update(Table table, uint32_t key, const Value *values, size_t count);
・レコード更新
int table_delete(Table table, uint32_t key);
・レコード削除
int table_range(Table table, uint32_t low, uint32_t high, RangeVisit visit, void *context);
・範囲検索



## 5. 処理フロー



## 6. 制約・注意事項



## 7. 今後の改善点


