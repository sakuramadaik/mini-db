> 旧形式の設計資料です。現在の実装は[ストレージエンジン v1](engine.md)を参照してください。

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

ページヘッダー、スロット構造、バイトオーダーなどの詳細については、[Page Manager 詳細設計](page_manager.md)を参照する。

ファイル全体の物理構造については、[Disk Manager 詳細設計](disk_manager.md)を参照する。

## 5. 処理方式

### 5.1 Record Manager初期化

1. 呼び出し元からDisk Managerへのポインタを受け取る。
2. RecordManager構造体にDisk Managerへのポインタを格納する。

```c
void record_manager_init(
    RecordManager *rm,
    DiskManager *disk
)
{
    rm->disk = disk;
}
```

Disk Managerは事前に初期化され、対象ファイルがオープンされていることを前提とする。

Record Managerの初期化処理ではファイルI/Oを行わない。

### 5.2 レコード検索

主キーを指定して対象レコードのRIDを取得する。

現行実装ではインデックスを使用せず、全ページ・全スロットを走査する。

#### 処理手順

1. Disk Managerから現在のページ数を取得する。
2. ページIDの昇順にページを読み込む。
3. スロットIDの昇順にレコードを取得する。
4. 未使用スロットを除外する。
5. 取得したレコードの主キーと検索条件を比較する。
6. 主キーが一致した場合はRIDを返却する。
7. 全ページの走査が完了しても一致しない場合はRECORD_NOT_FOUNDを返却する。

#### 処理イメージ

```text
record_find(id)
    |
    v
disk_get_page_count()
    |
    v
Page Loop
    |
    +-- disk_read_page()
    |
    +-- Slot Loop
          |
          +-- page_read()
          |
          +-- Compare ID
                |
                +-- Match    -> Return RID
                |
                +-- No Match -> Continue
```

対象レコードが見つかった時点で検索を終了する。

#### 検索コスト

ページ数をP、1ページあたりの最大スロット数をSとした場合、最悪時の計算量は以下となる。

```text
O(P * S)
```

現行仕様ではSが454に固定されているため、ページ数に対して線形に増加する。

```text
O(P)
```

最悪時のページ読み込み要求回数はP回となる。

ただし、OSのページキャッシュが存在するため、ページ読み込み要求回数と物理ストレージへのアクセス回数は必ずしも一致しない。

### 5.3 レコード追加

主キーの重複確認を行った後、空きスロットにレコードを格納する。

#### 処理手順

1. `record_find()` を使用して主キーの重複を確認する。
2. 同一主キーが存在する場合はRECORD_DUPLICATEを返却する。
3. 現在のページ数を取得する。
4. ページIDの昇順に既存ページを読み込む。
5. `page_insert()` を使用して空きスロットへの格納を試みる。
6. 格納に成功した場合は対象ページを書き込む。
7. 格納先のRIDを返却する。
8. 全既存ページに空きスロットが存在しない場合は新規ページを割り当てる。
9. 新規ページを初期化する。
10. 新規ページにレコードを格納する。
11. 新規ページを書き込む。
12. 格納先のRIDを返却する。

#### 処理イメージ

```text
record_insert()
    |
    v
record_find()
    |
    +-- Duplicate -> RECORD_DUPLICATE
    |
    v
Search Existing Pages
    |
    +-- Free Slot Found
    |       |
    |       v
    |   page_insert()
    |       |
    |       v
    |   disk_write_page()
    |       |
    |       v
    |   Return RID
    |
    +-- No Free Slot
            |
            v
        disk_allocate_page()
            |
            v
        page_init()
            |
            v
        page_insert()
            |
            v
        disk_write_page()
            |
            v
        Return RID
```

空のデータファイルに対する最初の追加処理では、新規ページ割り当て処理が実行される。

### 5.4 主キー重複確認

レコード追加前に、追加対象の主キーが既に存在していないことを確認する。

```c
RecordId existing;

int result = record_find(
    rm,
    record->id,
    &existing
);

if (result == RECORD_OK) {
    return RECORD_DUPLICATE;
}

if (result != RECORD_NOT_FOUND) {
    return RECORD_ERROR;
}
```

検索処理がRECORD_NOT_FOUNDを返却した場合のみ、レコード追加処理を継続する。

検索中にファイルI/Oエラーなどが発生した場合は、重複が存在しないとは判断せず、追加処理を中止する。

現行実装では単一スレッドによる操作を前提として主キーの一意性を管理する。

### 5.5 空き領域探索

既存ページをページIDの昇順に走査し、最初に格納可能となったページを使用する。

ページ内部の空きスロット探索はPage Managerに委譲する。

この方式をFirst Fit方式とする。

削除済みスロットが存在する場合は、新規ページを割り当てる前に再利用する。

現行実装では空きページの一覧や空き領域管理用のメタデータを保持しない。

### 5.6 新規ページ割り当て

既存ページに空きスロットが存在しない場合、新規ページを割り当てる。

1. `disk_allocate_page()` によってデータファイルを拡張する。
2. 割り当てられたページIDを取得する。
3. `page_init()` によってメモリ上のページを初期化する。
4. `page_insert()` によってレコードを格納する。
5. `disk_write_page()` によってページを書き込む。

ファイル領域の拡張とページ内部の初期化は独立した処理として実行する。

### 5.7 レコード取得

RIDを指定して対象レコードを取得する。

#### 処理手順

1. RIDからページIDを取得する。
2. Disk Managerを使用して対象ページを読み込む。
3. RIDからスロットIDを取得する。
4. Page Managerを使用して対象スロットのレコードを取得する。
5. 取得したレコードを呼び出し元へ返却する。

```text
RecordId
    |
    +-- Page ID -> disk_read_page()
    |
    +-- Slot ID -> page_read()
                       |
                       v
                     Record
```

RIDが既知である場合は、他のページを走査する必要がない。

主キーを指定してレコードを取得する場合は、呼び出し元が `record_find()` と `record_read()` を組み合わせて使用する。

### 5.8 レコード更新

主キーを指定して対象レコードのCodeを更新する。

#### 処理手順

1. `record_find()` によって対象レコードのRIDを取得する。
2. 対象レコードが存在しない場合はRECORD_NOT_FOUNDを返却する。
3. 対象ページを読み込む。
4. 更新後のRecord構造体を生成する。
5. `page_update()` によって対象スロットを更新する。
6. 更新後のページを書き込む。
7. 処理結果を返却する。

現行仕様では主キーの更新を許可せず、Codeのみを更新対象とする。

レコードサイズは固定長であるため、更新によるレコードの物理的な移動は発生しない。

更新前後でRIDは変化しない。

### 5.9 レコード削除

主キーを指定して対象レコードを削除する。

#### 処理手順

1. `record_find()` によって対象レコードのRIDを取得する。
2. 対象レコードが存在しない場合はRECORD_NOT_FOUNDを返却する。
3. 対象ページを読み込む。
4. `page_delete()` によって対象スロットを未使用状態にする。
5. 更新後のページを書き込む。
6. 処理結果を返却する。

削除されたスロットは、以降のレコード追加処理で再利用可能となる。

ページ内の全レコードが削除された場合でも、ページの解放やデータファイルの縮小は行わない。

### 5.10 ページ読み書き方式

現行実装では各処理内でPage型のローカル変数を使用する。

```c
Page page;
```

ページの読み込みは以下の方式で行う。

```c
disk_read_page(
    rm->disk,
    page_id,
    page.data
);
```

ページの書き込みは以下の方式で行う。

```c
disk_write_page(
    rm->disk,
    page_id,
    page.data
);
```

処理イメージを以下に示す。

```text
Data File
    |
    | disk_read_page()
    v
Memory Page
    |
    | page_insert()
    | page_update()
    | page_delete()
    v
Modified Memory Page
    |
    | disk_write_page()
    v
Data File
```

レコード操作によって変更されたページは、処理内でDisk Managerに書き込みを要求する。

現行実装ではDBMS独自のバッファキャッシュを保持しない。

ただし、OSのページキャッシュは利用される可能性がある。

### 5.11 永続化方式

レコードの追加・更新・削除時に、変更後のページを書き込む。

Record Manager自身は `disk_sync()` を実行しない。

そのため、レコード操作の正常終了は物理ストレージへの永続化完了を意味しない。

永続化が必要な場合は、呼び出し元がDisk Managerの `disk_sync()` を実行する。

将来的にはトランザクション管理機構およびログ管理機構と連携し、永続化のタイミングを制御する。

## 6. 外部インターフェース

### 6.1 公開関数

| 関数名 | 説明 |
|---|---|
| record_manager_init | Record Managerの初期化 |
| record_insert | レコードの追加 |
| record_find | 主キーによるRIDの検索 |
| record_read | RIDによるレコードの取得 |
| record_update | 主キーによるレコードの更新 |
| record_delete | 主キーによるレコードの削除 |

### 6.2 関数定義

```c
void record_manager_init(
    RecordManager *rm,
    DiskManager *disk
);

int record_insert(
    RecordManager *rm,
    const Record *record,
    RecordId *rid
);

int record_find(
    RecordManager *rm,
    uint32_t id,
    RecordId *rid
);

int record_read(
    RecordManager *rm,
    RecordId rid,
    Record *record
);

int record_update(
    RecordManager *rm,
    uint32_t id,
    uint32_t new_code
);

int record_delete(
    RecordManager *rm,
    uint32_t id
);
```

### 6.3 引数

| 引数 | 説明 |
|---|---|
| rm | Record Managerへのポインタ |
| disk | Disk Managerへのポインタ |
| record | 操作対象レコードまたは取得結果の格納先 |
| rid | レコードの格納位置または検索・追加結果の格納先 |
| id | 操作対象レコードの主キー |
| new_code | 更新後のCode |

### 6.4 戻り値

| 関数名 | 正常終了 | その他 |
|---|---|---|
| record_manager_init | なし | なし |
| record_insert | RECORD_OK | RECORD_DUPLICATE、RECORD_ERROR |
| record_find | RECORD_OK | RECORD_NOT_FOUND、RECORD_ERROR |
| record_read | RECORD_OK | RECORD_NOT_FOUND、RECORD_ERROR |
| record_update | RECORD_OK | RECORD_NOT_FOUND、RECORD_ERROR |
| record_delete | RECORD_OK | RECORD_NOT_FOUND、RECORD_ERROR |

RIDおよびレコードの取得結果は、ポインタ引数を通じて返却する。

出力引数は正常終了時のみ有効な結果として取り扱う。

### 6.5 呼び出し前提条件

- Record Managerが初期化済みであること。
- Disk Managerが有効であること。
- 対象データファイルがオープン済みであること。
- 各ポインタ引数が有効なメモリ領域を参照していること。
- 対象データファイルが現行の物理フォーマットに準拠していること。
- 他のスレッドまたはプロセスから同時に更新されないこと。

## 7. エラー処理

### 7.1 エラー検出

| 検出内容 | 戻り値 |
|---|---|
| 主キー重複 | RECORD_DUPLICATE |
| 対象レコードなし | RECORD_NOT_FOUND |
| 未使用スロットの取得 | RECORD_NOT_FOUND |
| 不正なスロットIDによる取得 | RECORD_ERROR |
| ページ数取得失敗 | RECORD_ERROR |
| ページ読み込み失敗 | RECORD_ERROR |
| ページ書き込み失敗 | RECORD_ERROR |
| 新規ページ割り当て失敗 | RECORD_ERROR |
| 更新時のページ操作失敗 | RECORD_ERROR |
| 削除時のページ操作失敗 | RECORD_ERROR |

### 7.2 下位コンポーネントのエラー処理

Disk ManagerまたはPage Managerの処理結果を確認し、Record Managerの戻り値に変換する。

Disk Managerで発生したファイルI/Oエラーは、原則としてRECORD_ERRORとして呼び出し元に通知する。

Page Managerの空きスロットなしを示す戻り値は、既存ページへの追加処理では異常終了とせず、次のページを探索するために使用する。

なお、現行の検索処理では `page_read()` が0以外を返却した場合に対象スロットを読み飛ばす。

検索時のスロットIDは有効範囲内に制限されているが、将来的にPage Managerのエラー種別が増加した場合は、未使用スロットと異常終了を明確に区別する必要がある。

### 7.3 エラー通知

Record Managerは独自の戻り値によって処理結果を通知する。

エラーメッセージの表示およびプロセスの終了は行わない。

Disk Manager由来のエラーについてはerrnoに情報が残る場合があるが、Record Manager全体としてerrnoの値は保証しない。

### 7.4 エラー発生時の整合性

レコード操作の途中でエラーが発生した場合、既に実行されたファイル操作の取り消しは行わない。

例えば、以下の状態が発生する可能性がある。

- 新規ページ割り当て後の書き込み失敗による未初期化ページの残存
- ページ書き込み途中のエラーによる部分的なデータ変更
- 異常終了によるページ内部の不整合
- 永続化前の障害による変更内容の消失

現行実装ではトランザクションの原子性および耐久性を保証しない。

これらの問題については、今後のREDO/UNDOおよび障害復旧機構の実装時に対応を検討する。

## 8. 設計判断

### 8.1 ヒープ方式の採用

レコードを主キー順に整列させず、空きスロットに格納する方式を採用する。

これにより、レコード追加時の並べ替えや既存レコードの移動が不要となり、実装を単純化できる。

一方、主キーによる効率的な検索には別途インデックスが必要となる。

将来的にはヒープ方式を維持したまま、B-tree Indexによる検索を追加することを想定する。

### 8.2 主キーとRIDの分離

主キーと物理的な格納位置を独立した情報として管理する。

主キーは論理的なレコード識別子として使用し、RIDは物理的なアクセスに使用する。

これにより、論理的な検索条件と物理的なデータアクセスを分離できる。

将来的にはインデックスを使用して主キーからRIDを取得し、RIDを使用して対象ページへアクセスする構成を想定する。

### 8.3 フルスキャン方式の採用

現行実装では主キー検索にフルスキャン方式を採用する。

インデックス管理を必要としないため、レコード管理の基本機能を独立して実装できる。

一方、データ件数の増加に伴って検索コストが増加する。

将来的にB-tree Indexを導入することで、検索時のページアクセス回数の削減を図る。

また、インデックス導入前後の性能を比較するための基準としても利用する。

### 8.4 First Fit方式の採用

ページIDおよびスロットIDの昇順に空き領域を探索し、最初に利用可能な領域を使用する。

空き領域管理用の追加データ構造が不要であり、実装を単純化できる。

一方、ページ数が増加した場合は空き領域の探索コストが増加する。

将来的には空きページリストやFree Space Mapなどの導入を検討する。

### 8.5 主キー重複確認の配置

主キーの一意性はページ単位ではなく、テーブル全体で保証する必要がある。

そのため、Page ManagerではなくRecord Managerで主キーの重複確認を行う。

現行実装では単一テーブルを対象としているが、将来的に複数テーブルや複数の制約を扱う場合は、制約管理機構への責務の移管も検討する。

### 8.6 ページ操作との責務分離

Record Managerはレコードの検索や格納先の決定を担当する。

Page Managerはページ内部の物理構造を担当する。

これにより、ページ内部のフォーマットを変更した場合でも、公開インターフェースを維持できる範囲ではRecord Managerへの影響を抑制できる。

### 8.7 Disk Managerとの責務分離

Record ManagerはOSのファイルI/Oインターフェースを直接使用しない。

ファイルアクセスをDisk Managerに委譲することで、レコード管理処理と物理ファイルアクセス処理を分離する。

将来的にはRecord ManagerとDisk Managerの間にBuffer Managerを導入することを想定する。

```text
Current Architecture

Record Manager
    |
    v
Disk Manager
    |
    v
Data File
```

```text
Future Architecture

Record Manager
    |
    v
Buffer Manager
    |
    v
Disk Manager
    |
    v
Data File
```

Page Managerは引き続きメモリ上のページ操作を担当する。

### 8.8 ページ書き込み方式

現行実装ではレコード操作によって変更されたページを、処理内でDisk Managerへ書き込む。

DBMS独自のバッファキャッシュやダーティーページ管理を導入せず、実装を単純化することを目的とする。

一方、同一ページに対する更新が繰り返される場合でも、ページの読み書き要求が繰り返し発生する。

将来的にはBuffer Managerによってページを保持し、ダーティーページの書き込みタイミングを制御する。

### 8.9 主キー更新の制限

現行仕様では主キーの更新を許可せず、Codeのみを更新対象とする。

主キー更新に伴う重複確認や、将来的なインデックスの更新処理を単純化することを目的とする。

### 8.10 スロット再利用方式

レコード削除時に後続レコードを移動せず、削除されたスロットを再利用する。

これにより、削除対象以外のレコードのRIDを維持できる。

一方、削除されたレコードのRIDが、再利用後に別のレコードを指す可能性がある。

現行実装ではRIDの世代管理を行わないため、削除済みレコードのRIDを継続して使用しないことを前提とする。

## 9. 制約・未決定事項

| 項目 | 現行仕様・今後の検討事項 |
|---|---|
| テーブル数 | 1テーブル固定 |
| カラム構成 | ID、Codeの2カラム固定 |
| データ型 | uint32_t |
| 主キー | ID |
| 主キー更新 | 未対応 |
| 複合主キー | 未対応 |
| NULL値 | 未対応 |
| レコードサイズ | 固定長 |
| レコード配置方式 | ヒープ方式 |
| レコード検索方式 | フルスキャン |
| 空き領域探索 | First Fit方式 |
| RID管理 | Page IDとSlot IDの組み合わせ |
| RIDの世代管理 | 未実装 |
| インデックス | 未実装 |
| Free Space Map | 未実装 |
| ページ解放 | 未実装 |
| データファイル縮小 | 未実装 |
| バッファキャッシュ | 未実装 |
| ダーティーページ管理 | 未実装 |
| 複数レコードの一括操作 | 未実装 |
| 範囲検索 | 未実装 |
| 全件取得インターフェース | 未実装 |
| 引数のNULL検証 | 未実装 |
| ページ破損検査 | 未実装 |
| 同時実行制御 | 未実装 |
| トランザクション管理 | 未実装 |
| COMMIT・ROLLBACK | 未実装 |
| REDO・UNDO | 未実装 |
| 障害復旧 | 未実装 |

現行実装ではレコード管理の基本機能を確立することを優先する。

### 9.1 性能上の課題

現行実装では以下の性能上の課題が存在する。

- 主キー検索時に全ページを走査する可能性がある。
- レコード追加時に重複確認と空き領域探索で複数回のページ走査が発生する。
- レコード更新・削除時に検索済みのページを再度読み込む。
- ページ数取得のたびにファイルサイズの取得処理が発生する。
- 同一ページに対する読み書き要求が繰り返し発生する。

これらについては、Buffer Manager、B-tree Indexおよび空き領域管理機構の導入によって改善を検討する。

### 9.2 今後の拡張方針

Record Managerの基本的な公開インターフェースを維持しながら、以下の機能との連携を検討する。

| コンポーネント | 連携目的 |
|---|---|
| Buffer Manager | ページアクセスの効率化 |
| Index Manager | 主キー検索の効率化 |
| Transaction Manager | トランザクション単位の操作管理 |
| Log Manager | REDO/UNDO情報の記録 |
| Lock Manager | 同時実行時の整合性維持 |
| Recovery Manager | 障害発生時のデータ復旧 |
| Catalog Manager | テーブルおよびカラム定義の管理 |

各コンポーネントの導入時には、Record Managerの責務およびインターフェースを必要に応じて再検討する。