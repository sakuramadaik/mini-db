# Buffer Manager

[全体構成](../architecture.md) · [公開ヘッダー](../../include/storage/buffer_manager.h) · [実装](../../src/storage/buffer/buffer_manager.c)

## 1. 目的・責務
メモリ上のデータを管理する。
キャッシュの役割を持つ。
ダーディレコードを管理し、ディスクへの書き込み判断を行う。

## 2. 関連コンポーネント

| 相手 | 呼び出しの方向 | 受け渡す情報 |
| --- | --- | --- |
|DiskManager  | 呼び出し先| 対象ファイル・ページ。バッファフレーム|
|PageManager  |双方向 | ページの読み込み。pagemanegerからの書き込みや読み込みの依頼を受ける|

将来的には空き容量を捜索する、フリースペースマネージャーを実装する予定。

## 3. データ構造

| 型名 | 役割 | 注目するメンバ・値 |
| --- | --- | --- |
| `BufferFrame` | メモリにロードされたページの管理| page:ページused：使用有無？pins：使用中？dirty：ディスクへの反映有無|
| `BufferManager` | バッファフレームの管理| BufferFrame：管理対象hits, misses：キャッシュのヒット/ミス？どのように使用するのか要確認|

## 4. 公開 API

| 関数名 | 目的・入出力 | 戻り値・失敗条件 |
| --- | --- | --- |
| `buffer_pin` |ページの取得・使用中の保護 | 指定したページのバッファフレームを取得する。また、pinsを加算することで保護を行う。メモリに存在しない場合はディスクから読み込みを行う。|
| `buffer_unpin` |使用中の保護の解除/Dirtyフラグの付与 |戻り値はなし |
| `buffer_flush` | Dirty状態のページをまとめてファイルに書き戻す|戻り値は処理の正常終了を知らせる。Write back失敗時は-1を設定する。 |
| `buffer_load` | 指定したページの内容を呼び出し元のPage構造体にコピーする| 戻り値は処理の正常/異常終了を知らせる|
| `buffer_store` |呼び出し元が変更したページをキャッシュに反映する | 戻り値は処理の正常/異常終了を知らせる|
| `buffer_new` |新しく使用するページを確保し、初期化する | 戻り値は処理の正常/異常終了を知らせる|
| `buffer_free` | 不要になったページを解放し、再利用可能な状態にする| 戻り値は処理の正常/異常終了を知らせる|

## 5. 処理フロー

5.1buffer_pin()
ページ取得要求
      ↓
キャッシュに存在する？
   ├─ Yes（Hit）
   │    ↓
   │  pinsを加算
   │
   └─ No（Miss）
        ↓
      空きフレームまたは
      追い出し対象を探索
        ↓
      必要なら書き戻し
        ↓
      ディスクから読み込み
        ↓
      pins = 1
        ↓
BufferFrameのポインタを返す

5.2buffer_unpin()
bufferのpinsを1減らし、使用中の解除を表現する。
変更を加えた場合、trueを引数に設定することで、Dirty状態にbufferを変更する。

5.3buffer_flush()
Dirty状態のbufferをまとめてファイルに書き戻す。
実行前

Frame 0  Page 5   dirty = false
Frame 1  Page 8   dirty = true
Frame 2  Page 3   dirty = true
Frame 3  Page 10  dirty = false

              ↓ buffer_flush()

       Page 8 を書き戻す
       Page 3 を書き戻す

              ↓
実行後

Frame 0  Page 5   dirty = false
Frame 1  Page 8   dirty = false
Frame 2  Page 3   dirty = false
Frame 3  Page 10  dirty = false

5.4 buffer_load() buffer_store()

load
Buffer Manager
┌─────────────┐
│ Page 5      │
└─────────────┘
       │
       │ コピー
       ▼
呼び出し元
┌─────────────┐
│ Page page   │
└─────────────┘

store
呼び出し元
┌─────────────┐
│ 変更済Page  │
└─────────────┘
       │
       │ コピー
       ▼
Buffer Manager
┌─────────────┐
│ Page 5      │
│ dirty=true  │
└─────────────┘

5.5 buffer_new()

新規ページ確保要求
        ↓
空きページが存在する？
     │
     ├─ Yes
     │    ↓
     │  Free Listから取得
     │
     └─ No
          ↓
        disk_allocate_page()
          ↓
        ファイルを拡張
          │
          ▼
    page_init()
          ↓
    type・owner設定
          ↓
    buffer_store()

5.6buffer_free()
1. ページを取得する。
2. 他で使用中、または解放済みでないか確認する。
3. ページを初期化する。
4. ページ種別を FREE_PAGE に変更する。
5. Free Listの先頭に追加する。
6. Dirty状態にする。

## 6. 制約・注意事項

全フレームが使用中かつメモリ上のページを追い出すことが出来ない時、メモリ上にページを書き出すことが出来ない。

## 7. 今後の改善点
