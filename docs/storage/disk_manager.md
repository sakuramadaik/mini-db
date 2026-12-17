# コンポーネント名
disk_manager
## 1. 目的・責務
- DBファイルの作成・オープン・クローズを行う。
- ページ単位でファイルの読み書きを行う。
- ファイル内のページ数の取得および新規ページの割り当てを行う。
- ファイルヘッダーの管理を行う。
- メモリ上の変更内容を永続化する。
## 2. 関連コンポーネント
コンポーネント	関係
page_manager	新規ページ割り当て時にページを初期化する
buffer_manager	ページの読み書きを依頼される。また、同期時にキャッシュの書き戻しを依頼する

## 3. データ構造
【PageId】
uint32_t　ページID
【DiskManager】
fd	OSが開いたファイルを識別するファイルディスクリプタ
pool	このDBファイルに対応するBuffer Managerへのポインタ
catalog	カタログの先頭ページID
free_head	空きページリストの先頭ページID
page_count	ファイル内の総ページ数
next_table	次に割り当てるテーブルID
【FileHeader】
magic	mini-dbのファイルであることを識別する
version	ファイルフォーマットのバージョン
size	ページサイズ
count	総ページ数
catalog	カタログの先頭ページID
free_head	空きページリストの先頭ページID
next_table	次に割り当てるテーブルID
reserved	将来の拡張用領域

## 4. 公開API
【int disk_open(DiskManager *dm, const char *path);】
	DBファイルを開き、管理情報とバッファを初期化する。ファイルが存在しなければ作成する
【int disk_close(DiskManager *dm);】
	変更内容を同期し、バッファを解放してファイルを閉じる
【int disk_read_page(DiskManager *dm, PageId page_id, void *buffer);】
指定したファイルを読み込む。ページIDを指定。メモリ上のbufferも指定する。
【int disk_write_page(DiskManager *dm, PageId page_id, const void *buffer);】
指定したファイルに書き込む。ページIDを指定。メモリ上のbufferも指定する。
【int disk_get_page_count(DiskManager *dm, uint32_t *page_count); 】
ファイル内のページ数をカウントする。
【int disk_allocate_page(DiskManager *dm, PageId *page_id);】
ファイルの末尾にページを追加する。
【int disk_sync(DiskManager *dm);
ファイルに書き込んだ内容を永続化する。

## 5. 処理フロー

## 6. 制約・注意事項

## 7. 今後の改善点
