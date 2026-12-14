# Tasks

## 1. 受け側 (n8n・シート) の更新 — 端末より先に行う

- [x] 1.1 n8n のスキーマ検証に、任意の `fw_version`（文字列、`minLength: 1`）を足し、`fw_version` ありの記録と、なしの記録が、どちらも 200 で受け付けられることを確認する（運用者）
- [x] 1.2 シートの最後に列 `fw_version` を足し、省略時は `unknown` を書くようにして、`{}` を送ると `fw_version` が `unknown` の行が追記されることを確認する（運用者）
- [ ] 1.3 既存の行の `fw_version` に `unknown` を入れる（運用者）
  - 運用者の作業。アーカイブ時点では未確認

## 2. スキーマと端末

- [x] 2.1 `schema/cat-feeding-event.schema.json` に任意の `fw_version`（`type: string`、`minLength: 1`）を足し、JSON として正しいことを確認する
- [x] 2.2 `build_event_json` に `fw_version` を渡せるようにし、使えない版（空・引用符・バックスラッシュ・制御文字・空白）は項目ごと省くようにして、`test/test_feeding_send` にテスト（版あり・`unknown`・`-dirty`・空・不正な文字・版なし）を追加し、`pio test -e native` が成功することを確認する
- [x] 2.3 `src/main.cpp` から `FW_VERSION` を渡し、`pio run -e coreink` が成功することを確認する

## 3. ドキュメント

- [x] 3.1 `docs/design.md` の「送信データ」と「ファームウェアの版」を、`fw_version` を送る内容に直し、「載せない」という記述が残っていないことを `grep -n "載せない" docs/design.md` で確認する
- [x] 3.2 `openspec validate add-fw-version-to-payload` が通ることを確認する

## 4. 実機確認

- [x] 4.1 1 の完了後に、`coreink-release` で書き込み、実機で送信して、`fw_version` が書かれた行がシートに追記されることを確認する

## Workflow follow-up

- 端末を書き込む前に、タスク 1 が済んでいることを確認する。
- 確認後に change をアーカイブする。
