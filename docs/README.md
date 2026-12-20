# mini-db ドキュメント

[設計書の作成進捗](progress.md) · [全体構成](architecture.md) · [機能一覧](features.md) · [CLI](cli.md)

## 学習の入口

| 観点 | 資料 |
| --- | --- |
| コンポーネント | [ストレージの概要](storage/engine.md) · [基盤の使い方](storage/foundation.md) · [個別設計書](progress.md) |
| 操作ごとの流れ | [処理フロー一覧](flows/README.md) |
| 保存形式 | [DB](formats/database_file.md) · [WAL](formats/wal_file.md) · [ページ](formats/page_layout.md) · [行](formats/tuple_layout.md) · [索引](formats/index_layout.md) |
| 理論 | [トランザクション](concepts/transaction.md) · [WAL](concepts/wal.md) · [障害復旧](concepts/recovery.md) · [バッファ管理](concepts/buffer_management.md) · [B+ ツリー](concepts/bptree.md) |
| 照合用の資料 | [保存仕様](storage/file_format.md) · [v2 実装計画](implementation/storage_v2.md) · [障害試験](implementation/storage_v2_faults.md) |

## 記入の分担

- AI が用意した部分は図、型・関数・配置の一覧、参照リンク、考察用の問い。
- 自分で記入する部分は空の見出し、表の「自分」列、問いへの回答。理論ノートは全項目を自分で記入する。

最初の例は [INSERT](flows/dml/insert.md) → [Heap Manager](storage/heap_manager.md) → [ページ配置](formats/page_layout.md)。
