# mini-db
# 自作データベース

## プロジェクト概要

本プロジェクトは、データベース管理システム（DBMS）の内部構造および動作原理を理解することを目的とした学習用のデータベース実装である。

実用的なデータベース製品の開発ではなく、データ管理、トランザクション管理、インデックス、バッファ管理、障害回復などの内部機構を自ら設計・実装することで、データベースに関する技術的な理解を深めることを重視する。

ユーザーインターフェースには対話型CLI（Command Line Interface）を採用し、各種データ操作および内部機構の動作確認を行う。

## 開発方針

- データベースの内部機構の実装を優先する。
- 各コンポーネントの責務を明確にし、保守性・拡張性を考慮する。
- 機能を段階的に実装し、動作検証を行う。
- 設計内容や実装状況をドキュメントとして管理する。

## 開発環境

| 項目 | 内容 |
| --- | --- |
| 実装言語 | C |
| OS | Linux（Ubuntu / WSL2） |
| ビルドツール | GNU Make |
| バージョン管理 | Git |

## ドキュメント

| ドキュメント | 概要 |
| --- | --- |
| [アーキテクチャ概要](docs/architecture.md) | システム全体の構成、各コンポーネントの責務および相互関係 |
| [CLIコマンド仕様](docs/cli.md) | 対話型CLIの操作方法、コマンド形式および動作仕様 |
| [実装機能一覧](docs/features.md) | 実装予定の機能、実装状況および現在の対応範囲 |
| [ストレージ概要](docs/storage/engine.md) | 保存形式、使い方、制約 |

### ストレージの詳細設計書

- [Database Manager・Page Allocator・Table Scan・Free Space Manager](docs/storage/foundation.md)

- [Disk Manager](docs/storage/disk_manager.md) · [Page Manager](docs/storage/page.md) · [Record Manager](docs/storage/record.md)
- [Buffer Manager](docs/storage/buffer_manager.md) · [Heap Manager](docs/storage/heap_manager.md)
- [Schema](docs/storage/schema.md) · [Tuple](docs/storage/tuple.md) · [Catalog Manager](docs/storage/catalog_manager.md)
- [B+ツリーインデックス](docs/storage/bptree.md)

## 開発状況

現在、段階的に設計および実装を進めている。

実装済みの機能および今後の実装予定については、[実装機能一覧](docs/features.md)を参照すること。

## 利用上の注意

本プロジェクトは学習を目的としたものであり、商用利用や本番環境での利用を想定していない。
