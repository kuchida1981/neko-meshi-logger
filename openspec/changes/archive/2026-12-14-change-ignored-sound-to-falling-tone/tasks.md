# Tasks

## 1. 二度押しの音を下降音にする

- [x] 1.1 `include/config.h` の `kBeepIgnoredHz` / `kBeepIgnoredMs` を、3 段（2000Hz・250ms、1500Hz・250ms、1000Hz・350ms）の定数に置き換え、`pio run -e coreink` が成功することを確認する
- [x] 1.2 `src/buzzer.cpp` の `kIgnored` を、3 段を順に（前の音が終わるのを待って）鳴らすようにし、`pio run -e coreink` と `pio test -e native` が成功することを確認する

## 2. ドキュメントと仕様

- [x] 2.1 `docs/design.md` の「長く低く」の記述 3 箇所（フロー図、動作表、確認項目）を下降音に直し、`grep -n "長く低" docs/design.md` が 0 件になることを確認する
- [x] 2.2 `openspec validate change-ignored-sound-to-falling-tone` が通ることを確認する

## 3. 実機確認

- [ ] 3.1 `coreink` 環境で実機に書き込み、記録（1回）・未送信（短く3回）・二度押し（下降音）の 3 種が、画面を見ずに聞き分けられることを確認する
  - 未実施のままアーカイブした。運用の中で確認する（2026-12-14 の判断）

## Workflow follow-up

- 実機確認後は、運用の端末を `coreink-release` で新しい版に書き込み直す（タグ → ビルド → 書き込み）。
- レビュー後に change をアーカイブし、`openspec/specs/feeding-sound/spec.md` が更新されていることを確認する。
