# Tuple

[進捗表](../progress.md) · [公開 API](../../include/storage/tuple.h) · [Tuple](../../src/storage/record/tuple.c) · [テスト](../../tests/storage/test_format_v2.c) · [関連型](../../include/storage/page_manager.h)

## 1. 目的・責務

## 2. 関連コンポーネント

```mermaid
flowchart TD
    U["呼び出し元"] --> V["Tuple"]
    R["Record"] --> V["Tuple"]
    V["Tuple"] --> M["Schema"]
```

## 3. データ構造

| 構造体 | 型 | メンバ | 役割（自分） |
| --- | --- | --- | --- |
| `Value` | `ColumnType` | `type` |  |
| `Value` | `bool` | `is_null` |  |
| `Value` | `uint32_t` | `integer` |  |
| `Value` | `int64_t` | `bigint` |  |
| `Value` | `bool` | `boolean` |  |
| `Value` | `const char *` | `text` |  |
| `Tuple` | `uint16_t` | `size` |  |
| `Tuple` | `uint8_t` | `bytes[PAYLOAD]` |  |

## 4. 公開 API

| 宣言 | 処理概要（自分） |
| --- | --- |
| `int tuple_encode(const Schema *schema, const Value *values, size_t count, Tuple *out)` |  |
| `int tuple_decode(const Schema *schema, const Tuple *tuple, Value *out, size_t capacity)` |  |

## 5. 設計上のポイント・疑問点

### 復号した文字列を参照できる期間はいつまでか

### 整数と文字列を含む1行を選び、変換前後のバイト配置を図にするとどうなるか。

### NULL と空文字列は保存時と復号時にどう区別されるか。
