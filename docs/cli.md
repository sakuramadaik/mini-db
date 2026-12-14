# CLIコマンド仕様

## 1. 概要

本システムでは、対話型CLIによってデータベースの操作および内部状態の確認を行う。

内部機構の実装および動作原理の理解を優先するため、標準SQLではなく独自の簡易コマンド体系を採用する。

本仕様は暫定仕様であり、実装に応じて変更する。

## 2. 基本仕様

- コマンドは改行によって実行する。
- コマンドおよび引数は空白で区切る。
- コマンドおよび予約語は大文字・小文字を区別しない。
- 文字列はダブルクォーテーションで囲む。
- 文字列の検索では大文字・小文字を区別する。

### テーブル構成

| カラム名 | データ型 | 備考 |
| --- | --- | --- |
| prime | 整数 | 主キー |
| value | 文字列 | 最大長未定 |

## 3. データ操作コマンド

### 3.1 SELECT

データの検索および取得を行う。

| コマンド | 処理内容 |
| --- | --- |
| `select all` | 全データ取得 |
| `select key [num]` | 主キー完全一致検索 |
| `select key between [num] and [num]` | 主キー範囲検索（両端を含む） |
| `select value [str]` | value完全一致検索 |
| `select count` | 全レコード数取得 |

### 3.2 INSERT

データの追加を行う。

| コマンド | 処理内容 |
| --- | --- |
| `insert key [num] value [str]` | レコード追加 |

主キーが重複する場合はエラーとする。

### 3.3 UPDATE

データの更新を行う。

| コマンド | 処理内容 |
| --- | --- |
| `update value [str] where all` | 全レコード更新 |
| `update value [str] where key [num]` | 主キー指定更新 |
| `update value [str] where key between [num] and [num]` | 主キー範囲指定更新 |
| `update value [str] where value [str]` | value指定更新 |

主キーの更新は対象外とする。

### 3.4 DELETE

データの削除を行う。

| コマンド | 処理内容 |
| --- | --- |
| `delete all` | 全レコード削除 |
| `delete key [num]` | 主キー指定削除 |
| `delete key between [num] and [num]` | 主キー範囲指定削除 |
| `delete value [str]` | value指定削除 |

## 4. トランザクション操作コマンド

| コマンド | 処理内容 |
| --- | --- |
| `commit` | トランザクションの確定 |
| `rollback` | 未確定トランザクションの取消 |

- データ更新時にトランザクションを自動的に開始する。
- COMMITまたはROLLBACKによってトランザクションを終了する。
- 未確定の変更は同一トランザクション内から参照可能とする。

## 5. 内部機構操作コマンド

内部機構の動作検証を目的として、通常のDBMSでは内部的に制御される処理を手動で実行可能とする。

| コマンド | 処理内容 |
| --- | --- |
| `dbw` | ダーティーページのデータファイルへの書き出し |
| `checkpoint` | チェックポイントの実行 |

DBW実行時は、WALの原則に従い、対象ページの変更に必要なログが永続化されていることを保証する。

チェックポイントの実行方式およびDBWとの連携については、内部機構の詳細設計時に定義する。

## 6. 内部状態確認コマンド

| コマンド | 処理内容 |
| --- | --- |
| `show buffer` | バッファキャッシュの状態表示 |
| `show page [num]` | 指定ページの内部情報表示 |
| `show index` | インデックス構造表示 |
| `show redo` | REDO情報表示 |
| `show undo` | UNDO情報表示 |
| `show transaction` | トランザクション状態表示 |
| `show checkpoint` | チェックポイント情報表示 |
| `show stats` | I/O回数などの統計情報表示 |

## 7. システム操作コマンド

| コマンド | 処理内容 |
| --- | --- |
| `help` | コマンド一覧表示 |
| `help [command]` | 指定コマンドの使用方法表示 |
| `exit` | 正常終了 |
| `crash` | 障害回復検証用の異常終了 |

正常終了時に未確定のトランザクションが存在する場合はROLLBACKを行う。

異常終了時は通常のデータベース終了処理を行わない。

## 8. 操作例

```
db> insert prime 100 value "sample"
db> commit
db> select prime 100

prime | value
------+--------
100   | sample

db> update value "test" where prime 100
db> show buffer
db> show undo
db> commit
db> show redo
db> dbw
db> checkpoint
db> show checkpoint
db> exit
```

各コマンドの実装状況については、[実装機能一覧](features.md)を参照する。
