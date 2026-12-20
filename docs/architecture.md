# mini-db のアーキテクチャ

mini-db は、複数のテーブルを 1 つの DB ファイルに保存する学習用データベース。

## 処理の入口

- [CLI](../src/cli/) は入力を Parser で解析し、Executor で `help` と `exit` を実行する。ストレージ層にはまだ接続していない。
- [ストレージ層](../src/storage/) は C API から利用する。[結合テスト](../tests/test_engine.c) でテーブル作成から行の読み書きまでを追える。

## 全体構成

矢印は主な呼び出し先と読み書きするファイルを示す。現在、DB 操作の入口は C API で、CLI は独立して動く。

```mermaid
flowchart TD
    CLI["CLI → Parser → Executor<br/>help / exit のみ"]
    API["C API<br/>アプリ・テストから利用"]
    API --> DB["Database Manager<br/>開閉・テーブル取得"]
    API --> ROW["Record Manager（行操作）<br/>Table Scan（全件走査）"]
    API --> TX["Transaction Manager<br/>BEGIN・COMMIT・ROLLBACK"]

    DB --> CAT["Catalog Manager<br/>テーブル定義と起点"]
    ROW --> CAT
    ROW --> IDX["B+ ツリー<br/>主キー → RecordId"]
    ROW --> HEAP["Heap Manager<br/>行の格納・取得"]
    ROW --> TUP["Schema / Tuple<br/>列定義・行の変換"]
    HEAP --> PAGE["Page Manager<br/>ページ内のスロット"]
    HEAP --> FSM["Free Space Manager<br/>空き容量の検索"]

    CAT --> BUF["Buffer Manager<br/>ページキャッシュ"]
    IDX --> BUF
    HEAP --> BUF
    IDX --> ALLOC["Page Allocator<br/>確保・再利用"]
    HEAP --> ALLOC
    ALLOC --> BUF
    ALLOC --> DISK["Disk Manager"]
    BUF --> DISK
    BUF --> LOG["Log Manager"]
    TX --> LOG
    DISK --> DATA[("DB ファイル<br/>カタログ・行・索引")]
    LOG --> WAL[("WAL ファイル<br/>更新・確定・取消の履歴")]
```

[Database 構造体](../include/storage/database.h) は、DB ごとに Disk・Buffer・Log・Transaction・Free Space の各 Manager の状態を保持する。起動時の復旧と Checkpoint の連携は次の図で示す。

## 更新と障害復旧

```mermaid
flowchart LR
    T[Transaction Manager] -->|COMMIT まで同期| L[Log Manager]
    B[Buffer Manager] -->|UNDO・REDO| L
    L --> W[(WAL)]
    B -->|WAL 同期後に書き戻す| D[Disk Manager]
    D --> F[(DB)]
    C[Checkpoint Manager] -->|全変更を同期| B
    C -->|完了記録| L
    R[Recovery Manager] -->|履歴を読む| L
    R -->|REDO| D
    R -->|未確定分を取り消す| T
```

未確定ページも追い出せる（STEAL）。COMMIT 時は WAL の同期で確定し、DB ページの書き戻しは後でもよい（NO-FORCE）。[障害試験の結果](implementation/storage_v2_faults.md) では、この二つを確かめる停止位置と復旧結果をまとめている。

## ストレージの構成

| コンポーネント | 役割 |
| --- | --- |
| [Database Manager](storage/foundation.md) | ファイル、キャッシュ、FSM の初期化・同期・終了 |
| [Transaction Manager](storage/transaction_manager.md) | テーブル作成・行更新には明示的 BEGIN が必須。単一 TX、ページ単位 UNDO、補償ログによる ROLLBACK |
| [Log Manager](storage/log_manager.md) | WAL の追記・同期・走査と採番復元。ページ書き戻し前に必要なログを同期 |
| [Checkpoint Manager](storage/checkpoint_manager.md) | 確定済みの Dirty ページと管理情報を同期し、復旧の基準点を記録 |
| [Recovery Manager](storage/recovery_manager.md) | 起動時に WAL を解析し、REDO と未完了 TX の UNDO を実行 |
| [Page Allocator](../src/storage/allocator/page_allocator.c) | ページ単位の確保と解放 |
| [Free Space Manager](../src/storage/fsm/free_space_manager.c) | ヒープ内の挿入候補を空き容量で検索 |
| [Table Scan](../src/storage/scan/table_scan.c) | ヒープ順の全件走査 |
| [Catalog Manager](../src/storage/catalog/catalog_manager.c) | テーブル名、列定義、データと索引の起点を管理する |
| [Record Manager](../src/storage/record/record_manager.c) | 行の操作を受け付け、データと索引を一緒に更新する |
| [Schema / Tuple](../src/storage/record/tuple.c) | 列定義に従って値の配列と保存用のバイト列を相互変換する |
| [B+ ツリー](../src/storage/index/bptree.c) | 主キーから行の保存位置を検索する |
| [Heap Manager](../src/storage/heap/heap_manager.c) | テーブルごとにデータページをつなぎ、行を格納する |
| [Page Manager](../src/storage/page/page_manager.c) | 1 ページ内の行の位置と空き領域を管理する |
| [Buffer Manager](../src/storage/buffer/buffer_manager.c) | ページをメモリに保持し、変更したページを書き戻す |
| [Disk Manager](../src/storage/disk/disk_manager.c) | DB ファイルを開閉し、ページ単位で読み書きする |

## 主キーから 1 行を読む流れ

1. `catalog_open` でテーブル名から操作対象の `Table` を取得する。
2. `table_find` で B+ ツリーを検索し、`RecordId`（ページ番号とページ内のスロット番号）を得る。
3. `table_read` でその位置から 1 行分のバイト列（`Tuple`）を取り出す。
4. `tuple_decode` で列定義に従って各列の値に戻す。

各処理で必要なページは Buffer Manager が提供し、キャッシュにない場合は Disk Manager がファイルから読み込む。

保存形式と制約は[ストレージエンジン v2](storage/engine.md)を参照。
