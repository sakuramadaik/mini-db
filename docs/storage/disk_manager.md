# Disk Manager

[アーキテクチャ概要](../architecture.md) · [公開ヘッダー](../../include/storage/disk_manager.h) · [実装](../../src/storage/disk/disk_manager.c)

## 1. 目的・責務

Disk Manager は、DB ファイルを **1 ページ（4,096 バイト）単位**で扱う。呼び出し側はページ ID を指定するだけで、ファイル内の位置を計算せずに読み書きできる。

- DB ファイルを作成・開閉し、ファイルヘッダーを初期化・検証する。
- ページを読み書きし、総ページ数の取得やファイル末尾へのページ追加を行う。
- 変更済みページとファイルヘッダーを書き出し、OS に永続化を要求する。

## 2. 関連コンポーネント

| コンポーネント | Disk Manager との関係 |
| --- | --- |
| [Page Manager](../../src/storage/page/page_manager.c) | Disk Manager がファイル末尾にページを追加するとき、`page_init` で新しいページを初期化する。 |
| [Buffer Manager](../../src/storage/buffer/buffer_manager.c) | キャッシュにないページの読み込みや変更済みページの書き込みを Disk Manager に依頼する。同期時は [Database Manager](foundation.md) から `buffer_flush` を呼び出す。 |

## 3. データ構造

### 3.1 PageId とファイル内の位置

`PageId` は `uint32_t` で表す、0 から始まるページ番号。ページ 0 は DB 全体の管理情報を保存するファイルヘッダー専用で、総ページ数にも含める。

```text
ページ ID       0               1               2
開始位置        0             4,096           8,192         12,288 バイト
                |---------------|---------------|---------------|
配置例          | FileHeader    | Catalog       | Heap          |
                |---------------|---------------|---------------|
```

開始位置は `page_id × PAGE_SIZE` で求める。例えばページ 2 は、ファイル先頭から 8,192 バイト進んだ位置で始まる。ページ 1 以降の用途は割り当て順によって変わる。

### 3.2 DiskManager と FileHeader

`DiskManager` はファイルを開いている間に使うメモリ上の管理情報。再び開いたときに必要な情報は、同期時に `FileHeader` へ保存する。保存形式を扱うのは Disk Manager 内部だけなので、`FileHeader` は `disk_manager.c` 内で定義する。

| メモリ上の DiskManager | ページ 0 の FileHeader | 用途 |
| --- | --- | --- |
| `fd` | — | OS が開いたファイルを識別するファイルディスクリプタ |
| `catalog` | `catalog` | テーブル定義をたどるための先頭ページ ID |
| `free_head` | `free_head` | 再利用できる空きページのリストの先頭 ID |
| `page_count` | `count` | 総ページ数。起動時復旧の後にファイルサイズから求めた値と照合する |
| `next_table` | `next_table` | 次に割り当てるテーブル ID |
| `metadata_lsn` | `metadata_lsn` | 管理情報の LSN |
| `database_id` | `database_id` | DB ごとに生成する 16 バイトの識別子 |
| — | `checksum` | [v2 の CRC32C](file_format.md) |
| — | `magic` | mini-db のファイルを識別する値 |
| — | `version` | ファイル形式のバージョン |
| — | `size` | 1 ページのバイト数 |
| — | `reserved` | 将来の拡張用に確保した領域 |

`fd` は開くたびに取得する。`catalog` と `free_head` の値が 0 のときは、対応するリストが空であることを示す。

## 4. 公開 API

全関数の第 1 引数は `DiskManager *dm`。戻り値は成功時に `0`、失敗時に `-1`。取得したページ数やページ ID は、呼び出し側が渡したポインタの先に書き込む。

| 呼び出し例 | 動作 |
| --- | --- |
| `disk_read_page(&dm, id, buf)` | 指定ページから `buf` へ 1 ページ分を読み込む。 |
| `disk_get_page_count(&dm, &count)` | ファイルサイズから算出した総ページ数を `count` に格納する。 |

### 内部の物理更新

以下は [file_io.h](../../src/storage/disk/file_io.h) に限定する。通常の更新は ACTIVE 中に Buffer Manager と Page Allocator を経由する。初期化・起動時復旧・ROLLBACK の復元処理は内部で直接 I/O を行う。

| 呼び出し例 | 動作 |
| --- | --- |
| `disk_write_page(&dm, id, buf)` | `buf` から既存の指定ページへ 1 ページ分を書き込む。 |
| `disk_allocate_page(&dm, &page)` | 末尾に 1 ページ追加し、呼び出し側が WAL に記録した初期イメージを書き込む。 |

## 5. 処理フロー

### 5.1 ファイルを開く

`database_open` から呼ばれる `file_open_db` はファイルのサイズを確認し、空なら初期化し、データがあればヘッダーを検証する。

```mermaid
flowchart TD
    A["ファイルを開く"] --> B["ファイルサイズを取得"]
    B --> C{"空ファイルか"}
    C -->|はい| D["管理情報を初期化し、ページ 0 を確保"]
    D --> E["file_sync_db で初期ヘッダーを保存"]
    C -->|いいえ| F["ページ 0 を読み込む"]
    F --> G{"形式・CRC・識別情報は妥当か"}
    G -->|はい| H["管理情報をメモリに復元"]
    G -->|いいえ| I["ファイルを閉じて失敗"]
    E --> J["利用開始"]
    H --> K["WAL から復旧し、サイズを検証"] --> J
```

- **空ファイル**では `catalog = 0`、`free_head = 0`、`next_table = 1`、ページ 0 の確保後に `page_count = 1` とする。
- **既存ファイル**ではページ 0 の CRC32C、形式、Database ID を確認する。ページ数と管理情報は WAL を使って復元する。

図では入出力の失敗を省略した。ファイルを開いた後に失敗した場合は、確保済みの資源を解放して `-1` を返す。

### 5.2 ページを読み書きする

```text
読み込み  ファイルの指定位置 ── pread  ──▶ 呼び出し側の buf
書き込み  ファイルの指定位置 ◀── pwrite ── 呼び出し側の buf
```

読み込み後に CRC32C と通常ページの ID を検証する。書き込み時は転送前に CRC32C を再計算する。

1. ページ ID から開始位置を求める。書き込み時は、指定 ID が総ページ数未満であることも確認する。
2. 1 回の入出力で 4,096 バイトに届かなければ、処理済みの分だけ位置を進めて残りを転送する。
3. シグナルによる中断（`EINTR`）は再試行する。途中で転送量が 0 になった場合や、ほかのエラーが起きた場合は失敗する。

### 5.3 ページを追加する

`page_allocate` は、空きページがあれば `free_head` から取り出して再利用する。空きがないときに `disk_allocate_page` を呼び出す。

```text
追加前   [ 0 ][ 1 ][ 2 ]        総ページ数 3
追加後   [ 0 ][ 1 ][ 2 ][ 3 ]   総ページ数 4
                          ↑
                  新しい ID は追加前の総ページ数
```

1. Page Allocator が初期ページと新しい管理情報を WAL に記録・同期する。Disk Manager は現在の総ページ数と指定 ID の一致を確認する。
2. `ftruncate` でファイルを 1 ページ分拡張する。
3. `page_init` で初期化したページを書き込む。失敗した場合は元のサイズへの復元を試みる。
4. 成功したら `dm->page_count` を更新する。

この時点でファイルは拡張済みだが、ページ 0 の `count` に新しい総ページ数が反映されるのは次の同期時となる。

### 5.4 変更を同期して閉じる

DB の開閉と同期は [Database Manager](foundation.md) が管理する。[内部 API](../../src/storage/disk/file_io.h) の `file_sync_db` はヘッダーを書き出し、`fsync` で OS に永続化を要求する。

```mermaid
sequenceDiagram
    participant DB as Database Manager
    participant BM as Buffer Manager
    participant DM as Disk Manager
    participant FSM as Free Space Manager
    participant LM as Log Manager
    DB->>LM: log_flush
    DB->>BM: buffer_flush
    loop 変更済みページごと
        BM->>DM: file_write_frame
    end
    DB->>DM: file_sync_db
    opt database_close の場合
        DB->>LM: CHECKPOINT を追記・同期し WAL を閉じる
        DB->>FSM: fsm_destroy
        DB->>DB: キャッシュからディスクへの参照を外す
        DB->>DM: file_close_db
    end
```

図は IDLE での正常時の流れ。終了時に未確定の更新があれば先に ROLLBACK し、取消に失敗した場合は再試行できるよう開いたまま返す。`database_sync` 後は DB を使い続けられる。`database_close` は同期に失敗しても終了処理を行い、`-1` を返す。


## 6. 制約・注意事項

- 読み書き用の `buf` には少なくとも `PAGE_SIZE` バイトを確保する。ページ 0 はヘッダー専用とする。
- 通常のページ操作には `buffer_load` と `buffer_store` を使う。直接ファイルを読み書きすると、キャッシュとファイルの内容が食い違うことがある。
- 部分書き込みで末尾が欠けた場合は `file_recover_size` で WAL に基づいてサイズを修復する。復旧後のサイズはページサイズの倍数で、総ページ数の上限は `UINT32_MAX`。
- 同じ DB ファイルは同時に複数開かない。異常終了後は [Recovery Manager](recovery_manager.md) が起動時に復旧する。

## 7. 今後の改善点

- **型の区別** — 現在は `page_count` と `next_table` も `PageId` 型。件数とテーブル ID を用途に合った型に分け、ページ ID との取り違えを減らす。
