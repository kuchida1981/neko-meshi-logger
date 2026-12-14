# Tasks

## 1. 版の決定と埋め込み

- [x] 1.1 `FW_VERSION` が未定義なら `"unknown"` を定義するヘッダを `include/` に追加し、`native` の既存テストがビルド・成功することを `pio test -e native` で確認する
- [x] 1.2 `git describe --tags --dirty` の結果 (失敗時は `unknown`) を `-DFW_VERSION` として注入する `pre:` スクリプトを追加し、`coreink` 環境の `extra_scripts` に登録する。タグ付きコミット・タグより先・未コミットの変更・タグなし・`.git` なしのそれぞれで、決まる版が仕様どおりであることを確認する
- [x] 1.3 `src/main.cpp` の `Serial.begin` 直後に `[boot] version=<FW_VERSION>` を出力し、`pio run -e coreink` が成功することを確認する
- [x] 1.4 実機に書き込み、シリアルログに版が出力されることを確認する (タグ `0.1.0` のコミットでは `0.1.0`)

## 2. 互換性とドキュメント

- [x] 2.1 webhook に送る JSON が変わっていないことを確認する (`pio test -e native` の送信関連テストが成功し、`schema/cat-feeding-event.schema.json` に版の項目がない)
- [x] 2.2 `docs/design.md` に版の決め方 (Git タグ、`v` なしの SemVer、`unknown` のフォールバック、リリースはクリーンなタグ付きコミットからビルドすること) を追記し、記述がスクリプトの挙動と一致することを確認する

## Workflow follow-up

- レビュー後に change をアーカイブする。
- アーカイブ後に、`openspec/specs/firmware-version/` が作られていることを確認する。
