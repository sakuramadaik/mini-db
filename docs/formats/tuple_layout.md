# Tuple の保存形式

[進捗表](../progress.md) · [Tuple](../../src/storage/record/tuple.c)

## 1. 概要

## 2. データレイアウト

```text
Tuple.bytes = [len 1][value 1] … [len n][value n]
1 column    = [ 2 B ][ N B ]
```

### 各列の先頭基準

| 位置（B） | 長さ（B） | フィールド | 役割（自分） |
| --- | --- | --- | --- |
| 0 | 2 | `len` |  |
| 2 | N | `value` |  |

## 3. 設計上のポイント・疑問点

### NULL と空文字の長さはどう違うか

### Tuple.size はどこに保存されるか

### 行の最大サイズはどう決まるか
