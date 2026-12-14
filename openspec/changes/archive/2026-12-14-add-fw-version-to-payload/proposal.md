# Proposal

## Why

端末が送る記録を「どの版のファームウェアが送ったか」で追えるようにしたい。版ごとに課題を切り分けられる。版は起動ログにしか出ておらず（`add-firmware-version`）、記録には載っていない (#16)。

## What Changes

- webhook の JSON に、任意の項目 `fw_version`（文字列）を加える。値は端末のファームウェアの版（`FW_VERSION`）。`unknown` や `-dirty` の版も、そのまま受け付ける。
- スキーマ `schema/cat-feeding-event.schema.json` に `fw_version` を足す。必須にはしない（版のない古い端末の記録を、400 にしない）。長さの上限は設けない（空文字は断る）。
- n8n は、`fw_version` がない記録を `unknown` として扱い、スプレッドシートの列 `fw_version` に書く。
- 端末は、`fw_version` として送るのは送信時のファームウェアの版とする（未送信キューの形式は変えない）。版が使えない文字を含む・空のときは、項目ごと送らない。
- 既存の記録（版なし）の列は、運用者がシート上で `unknown` を入れる（このリポジトリの範囲外）。

## Capabilities

### New Capabilities
<!-- なし -->

### Modified Capabilities
- `feeding-webhook`: シートの列に `fw_version` を加え、省略されたときは `unknown` にする。
- `feeding-send`: 送る項目に `fw_version` を加える。

## Impact

- `schema/cat-feeding-event.schema.json`: `fw_version` の追加（任意）。
- `lib/feeding_logic`（`send_logic`）: JSON の組み立て。`src/main.cpp`: 版を渡す。`test/test_feeding_send`: テストの追加。
- `docs/design.md`: 送信データ・版の節。
- **n8n ワークフローとシート（リポジトリの外）**: スキーマの更新、`fw_version` 列の追加、省略時の `unknown`。**端末より先に更新する**（古いスキーマのままだと、`fw_version` を送った端末の記録は 400 で断られ、端末が捨てる）。
