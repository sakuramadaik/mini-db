# page Manager

## 1. 目的・責務
ページの管理を行う。
ページはヘッダー部とdata部に分かれる。
dataは複数のレコードを格納可能で、SlotIdという単位で管理する。
レコードのサイズとIDを管理するが、内部構造については本コンポーネントの責務外とする。

## 2. 関連コンポーネント
【record_manager】
record_managerが管理するレコードをページに書き込むことが可能。

## 3. データ構造
【RecordId】
PageIDとSlotIdを持ち、ファイル内のレコードを一意に特定する。
【PageHeader】
ページヘッダー。ページID、タイプ、オーナーなどの情報を持つ。
count, lower, upperあたりは用途が現状不明。
【Page】
ヘッダーとdataで構成される。合計で4096バイトである。
【Tuple】
行データで、sizeとデータ部分を持つ。データ部分はヘッダーを除くページ全体のサイズだが、書き込み時や読み込み時はsizeに格納された大きさのデータとして扱える。

## 4. 公開API
void page_init(Page *, PageId);
・初期化処理を行う。ページ内のデータを初期状態にする。
PageId page_get_id(const Page *);
指定したページのIDを取得する。
uint32_t page_get_record_count(const Page *);
指定したページ内のレコード数を取得する。
int page_add(Page *, const Tuple *, SlotId *);
ページにレコードを挿入する。挿入位置はSlotIdを使用する。
int page_get(const Page *, SlotId, Tuple *);
不明。ページのレコードを取得する？
int page_replace(Page *, SlotId, const Tuple *);
ページ内のレコードを書き換える。更新位置はSlotIdを使用する。
int page_delete(Page *, SlotId);
ページ内のレコードを削除する。削除位置はSlotIdを使用する。

## 5. 処理フロー

## 6. 制約・注意事項

## 7. 今後の改善点