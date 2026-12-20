# Schema

[進捗表](../progress.md) · [公開 API](../../include/storage/schema.h) · [Schema](../../src/storage/record/tuple.c) · [テスト](../../tests/storage/test_format_v2.c)

## 1. 目的・責務

## 2. 関連コンポーネント

```mermaid
flowchart TD
    C["Catalog"] --> M["Schema"]
    R["Record"] --> M["Schema"]
    V["Tuple"] --> M["Schema"]
```

## 3. データ構造

| 構造体 | 型 | メンバ | 役割（自分） |
| --- | --- | --- | --- |
| `Column` | `char` | `name[NAME_BYTES]` |  |
| `Column` | `uint16_t` | `type` |  |
| `Column` | `uint16_t` | `size` |  |
| `Column` | `uint8_t` | `nullable` |  |
| `Column` | `uint8_t` | `primary_key` |  |
| `Schema` | `uint32_t` | `column_count` |  |
| `Schema` | `Column` | `columns[MAX_COLUMNS]` |  |

## 4. 公開 API

| 宣言 | 処理概要（自分） |
| --- | --- |
| `int schema_key(const Schema *)` |  |

## 5. 設計上のポイント・疑問点

### ColumnType ごとにどんな制約があるか

### 主キーが2列目にある場合、schema_key は何を返すか。

### 列名の重複や主キーの指定に誤りがあると、どこで検出されるか。
