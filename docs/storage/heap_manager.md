# Heap Manager

[全体構成](../architecture.md) · [公開ヘッダー](../../include/storage/heap_manager.h) · [実装](../../src/storage/heap/heap_manager.c)

## 1. 目的・責務
レコードの格納や削除/更新などを実施するためのコンポーネント。

## 2. 関連コンポーネント

| 相手 | 呼び出しの方向 | 受け渡す情報 |
| --- | --- | --- |
| buffer manager|Heap Manager→buffer manager | 操作したいページの情報|
| page manager|Heap Manager→page manager | 操作したいページの情報|
| record manager|record Manager→Heap manager | 操作したいレコードの情報|
| catalog manager|Heap Manager→Catalog manager | テーブルの情報|

## 3. データ構造

| 型名 | 役割 | 注目するメンバ・値 |
| --- | --- | --- |
| `TableInfo` | ページ情報を保持する| schema、PageID（first, last, root）|
| `RecordId` |レコードの論理位置を示す | PageID、SlotID|
| `Page` |Buffer Managerが扱えるデータ単位 | |
| `Tuple` |レコードの物理情報 | |

## 4. 公開 API

| 関数名 | 目的・入出力 | 戻り値・失敗条件 |
| --- | --- | --- |
| `heap_insert` |ページにレコードを格納する | |
| `heap_read` | ページのレコードを読み込む| |
| `heap_replace` | ページのレコードを更新する| |
| `heap_delete` | ページのレコードを削除する| |

## 5. 処理フロー

> heap_insert で既存ページに空きがないとき、どのページのリンクが変わるか。

<!-- 処理の順序や操作前後の状態を記入 -->

## 6. 制約・注意事項

> 先頭・中間・末尾の各ページで最後の行を削除すると、何が変わるか。

<!-- コードやテストで確認したことを記入 -->

## 7. 今後の改善点

<!-- 気づいた課題と改善案を記入 -->
