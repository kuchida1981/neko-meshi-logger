# Spec Delta

## MODIFIED Requirements

### Requirement: 受け付けた記録をシートに追記する
Webhook は、認証とスキーマ検証を通したデータを、Google Spreadsheet に1行追記しなければならない (SHALL)。列は `fed_at`、`received_at`、`device`、`battery_v`、`fw_version` とする。`fed_at` と `received_at` は日本時間の `yyyy-MM-dd HH:mm:ss` で書く。Webhook は、追記の完了を待たずに、200 と `{"ok":true}` を返さなければならない (SHALL)。応答の速さは、Google Spreadsheet の速さに左右されてはならない (MUST NOT)。

#### Scenario: すべての項目があるとき
- **WHEN** `{"fed_at":"2026-12-11T00:57:49+09:00","device":"hogoe","battery_v":3.92,"fw_version":"0.3.0"}` を送る
- **THEN** `fed_at` が `2026-12-11 00:57:49`、`fw_version` が `0.3.0` の行が追記され、`received_at` には受信時刻が入る

#### Scenario: 後から届いた記録
- **WHEN** 受信時刻より前の `fed_at` を持つ記録を送る
- **THEN** `fed_at` は押した時刻のまま記録される

#### Scenario: 開発中の版
- **WHEN** `fw_version` が `0.2.1-3-g1a2b3c4-dirty` や `unknown` の記録を送る
- **THEN** 断らずに受け付け、その文字列がそのまま `fw_version` の列に書かれる

#### Scenario: 追記が遅い
- **GIVEN** Google Spreadsheet への追記に 10 秒かかる
- **WHEN** 正しい記録を送る
- **THEN** 追記の完了を待たずに、200 が返る

## ADDED Requirements

### Requirement: 追記に失敗したら通知する
Webhook は、200 を返したあとで Google Spreadsheet への追記に失敗したとき、Discord に通知しなければならない (SHALL)。200 を返したあとは端末が再送しないので、通知には、手でシートに足せるように、その記録の内容（`fed_at`、`device`、`battery_v`、`fw_version`）を含める。追記に成功した記録についての「ごはんをあげたよ」の通知と電池の通知は、追記が成功したときだけ送る。

#### Scenario: 追記が失敗した
- **GIVEN** Google Spreadsheet への追記が失敗する
- **WHEN** 正しい記録を送る
- **THEN** 200 が返り、記録の内容を含む失敗の通知が Discord に届く

#### Scenario: 追記が成功した
- **WHEN** 正しい記録を送る
- **THEN** 200 が返り、行が追記され、失敗の通知は届かない
