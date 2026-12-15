# Record Manager 詳細設計

## 1. 概要

Record Managerは、DBMSにおける論理的なレコードの管理を担当するコンポーネントである。

Disk ManagerおよびPage Managerが提供するインターフェースを利用し、複数ページを横断したレコードの検索・追加・取得・更新・削除を行う。

上位コンポーネントに対してレコード単位の操作を提供し、データファイル内の物理的な配置やページの読み書きに関する処理を隠蔽する。

現行実装では単一テーブルを対象とし、インデックスを使用せずに全ページを走査することでレコードの検索を行う。

### 関連ソース

- `src/storage/record/record_manager.c`
- `include/storage/record_manager.h`

### 関連コンポーネント

- [Disk Manager](disk_manager.md)
- [Page Manager](page_manager.md)

## 2. 責務

### 2.1 担当する責務

- レコード管理情報の初期化
- 主キーによるレコード検索
- 主キーの重複確認
- レコードの物理的な格納位置の管理
- 空きページの探索
- 新規ページの割り当て要求
- レコードの追加
- レコードの取得
- レコードの更新
- レコードの削除
- 下位コンポーネントの処理結果の管理

### 2.2 担当しない責務

- ファイルディスクリプタの管理
- ファイルオフセットの算出
- OSへの直接的なファイルI/O
- ページ内部の物理フォーマットの管理
- シリアライズ・デシリアライズ
- SQLの構文解析
- インデックスの管理
- バッファキャッシュの管理
- トランザクション管理
- 障害復旧
- 同時実行制御

### 2.3 コンポーネント間の関係

```text
       CLI / Execution Engine
                 |
                 v
          Record Manager
            |         |
            v         v
      Disk Manager  Page Manager
            |         |
            v         v
       Data File    Memory Page
```

Record ManagerはDisk Managerを通じてページの読み書きを行い、Page Managerを通じてメモリ上のページを操作する。

Disk ManagerとPage Managerを組み合わせることで、レコード単位の操作を実現する。

## 3. データ構造

### 3.1 RecordManager

レコード管理に必要な情報を保持する構造体である。

```c
typedef struct {
    DiskManager *disk;
} RecordManager;
```

| メンバ | 型 | 説明 |
|---|---|---|
| disk | DiskManager * | 利用するDisk Managerへのポインタ |

Record ManagerはDisk Managerへの参照を保持する。

Disk Manager自体の生成・破棄およびファイルの開閉は、呼び出し元の責務とする。

### 3.2 RecordId

レコードの物理的な格納位置を表現する構造体である。

```c
typedef struct {
    PageId page_id;
    SlotId slot_id;
} RecordId;
```

| メンバ | 型 | 説明 |
|---|---|---|
| page_id | PageId | レコードが格納されているページの識別子 |
| slot_id | SlotId | ページ内のスロット識別子 |

RecordIdはRID（Record Identifier）として使用する。

ページIDとスロットIDの組み合わせによって、対象データファイル内のレコードの格納位置を特定する。

### 3.3 Record

論理的なレコードを表現する構造体である。

```c
typedef struct {
    uint32_t id;
    uint32_t code;
} Record;
```

| メンバ | 型 | 説明 |
|---|---|---|
| id | uint32_t | レコードの識別子（主キー） |
| code | uint32_t | レコードのコード値 |

Record構造体はPage Managerのヘッダーファイルで定義する。

Record Managerは論理的なレコードとして取り扱い、物理的なバイト列への変換はPage Managerに委譲する。

### 3.4 Page

ページの読み込みおよび操作に使用する一時的なデータ構造である。

```c
typedef struct {
    uint8_t data[PAGE_SIZE];
} Page;
```

Record Managerは各処理内でPage型のローカル変数を生成し、Disk Managerから読み込んだページデータを保持する。

現行実装では関数の呼び出しをまたいだページの保持は行わない。

### 3.5 戻り値定数

```c
#define RECORD_OK          0
#define RECORD_ERROR      -1
#define RECORD_NOT_FOUND   1
#define RECORD_DUPLICATE   2
```

| 定数 | 値 | 説明 |
|---|---:|---|
| RECORD_OK | 0 | 正常終了 |
| RECORD_ERROR | -1 | 処理エラー |
| RECORD_NOT_FOUND | 1 | 対象レコードなし |
| RECORD_DUPLICATE | 2 | 主キー重複 |

## 4. 物理フォーマット

### 4.1 レコードの配置方式

現行仕様では、レコードを主キー順に整列させず、空き領域に格納するヒープ方式を採用する。

データファイルは複数の固定長ページによって構成され、各ページは複数の固定長スロットを保持する。

```text
Data File
+----------------------------------+
| Page 0                           |
| +------------------------------+ |
| | Slot 0 : ID=100, Code=200    | |
| | Slot 1 : ID=300, Code=400    | |
| | Slot 2 : Unused              | |
| | ...                          | |
| +------------------------------+ |
+----------------------------------+
| Page 1                           |
| +------------------------------+ |
| | Slot 0 : ID=200, Code=500    | |
| | Slot 1 : Unused              | |
| | ...                          | |
| +------------------------------+ |
+----------------------------------+
```

レコードの論理的な順序と物理的な格納順序は一致するとは限らない。

### 4.2 主キーとRIDの関係

主キーはレコードを論理的に識別するための値であり、RIDはレコードの物理的な格納位置を示す値である。

| 主キー | Page ID | Slot ID |
|---:|---:|---:|
| 100 | 0 | 0 |
| 300 | 0 | 1 |
| 200 | 1 | 0 |

上記の対応関係は説明用の例であり、現行実装では独立した対応表を保持しない。

主キーからRIDを取得する場合は、実際のページを走査して対象レコードを検索する。

```text
Primary Key
     |
     | record_find()
     v
RecordId
     |
     +-- Page ID
     |
     +-- Slot ID
```

### 4.3 物理位置の算出

レコードの格納位置は、以下の情報によって特定できる。

```text
page_offset = page_id * PAGE_SIZE

slot_offset = PAGE_HEADER_SIZE + slot_id * SLOT_SIZE

physical_offset = page_offset + slot_offset
```

例えば、Page IDが1、Slot IDが2の場合は以下となる。

```text
page_offset = 1 * 4096
            = 4096

slot_offset = 8 + 2 * 9
            = 26

physical_offset = 4096 + 26
                = 4122
```

対象スロットの開始位置は、データファイルの先頭から4122バイト目のオフセットとなる。

ただし、Record Manager自身は物理オフセットの算出を行わない。

ページの物理位置の算出はDisk Manager、スロットの物理位置の算出はPage Managerの責務とする。

### 4.4 RIDの永続化

現行実装ではRIDを独立したデータとしてファイルに保存しない。

レコードの物理的な格納位置からRIDを特定する。

将来的にはB-tree IndexのリーフノードなどにRIDを格納することを想定する。

### 4.5 ページおよびスロットの物理構造