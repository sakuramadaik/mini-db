# Buffer Manager

[全体構成](../architecture.md) · [公開ヘッダー](../../include/storage/buffer_manager.h) · [実装](../../src/storage/buffer/buffer_manager.c)

## 1. 目的・責務

<!-- このコンポーネントが担当すること、ほかに任せること -->

## 2. 関連コンポーネント

| 相手 | 呼び出しの方向 | 受け渡す情報 |
| --- | --- | --- |
| | | |

## 3. データ構造

| 型名 | 役割 | 注目するメンバ・値 |
| --- | --- | --- |
| `BufferFrame` | | |
| `BufferManager` | | |

## 4. 公開 API

| 関数名 | 目的・入出力 | 戻り値・失敗条件 |
| --- | --- | --- |
| `buffer_pin` | | |
| `buffer_unpin` | | |
| `buffer_flush` | | |
| `buffer_load` | | |
| `buffer_store` | | |
| `buffer_new` | | |
| `buffer_free` | | |

## 5. 処理フロー

> キャッシュに目的のページがある場合とない場合で、buffer_pin の処理はどう変わるか。

<!-- 処理の順序や操作前後の状態を記入 -->

## 6. 制約・注意事項

> 全フレームが使用中のとき、どのような結果になるか。

<!-- コードやテストで確認したことを記入 -->

## 7. 今後の改善点

<!-- 気づいた課題と改善案を記入 -->
