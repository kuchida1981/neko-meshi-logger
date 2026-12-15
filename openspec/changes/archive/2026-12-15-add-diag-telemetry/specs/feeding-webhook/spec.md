# Spec Delta

## MODIFIED Requirements

### Requirement: 受け付けた記録をシートに追記する
Webhook は、認証とスキーマ検証を通したデータを、Google Spreadsheet に1行追記しなければならない (SHALL)。列は `fed_at`、`received_at`、`device`、`battery_v`、`fw_version`、`diag` とする。`fed_at` と `received_at` は日本時間の `yyyy-MM-dd HH:mm:ss` で書く。Webhook は、追記の完了を待たずに、200 と `{"ok":true}` を返さなければならない (SHALL)。応答の速さは、Google Spreadsheet の速さに左右されてはならない (MUST NOT)。

#### Scenario: すべての項目があるとき
- **WHEN** `{"fed_at":"2026-12-11T00:57:49+09:00","device":"hogoe","battery_v":3.92,"fw_version":"0.3.0","diag":"q=2;wifi=3400"}` を送る
- **THEN** `fed_at` が `2026-12-11 00:57:49`、`fw_version` が `0.3.0`、`diag` が `q=2;wifi=3400` の行が追記され、`received_at` には受信時刻が入る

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

### Requirement: 省略された項目を補う
Webhook は、`fed_at` がないときは受信時刻を、`device` と `fw_version` がないときは `unknown` を使わなければならない (SHALL)。`battery_v` と `diag` がないときは空欄にする。

#### Scenario: 空のオブジェクト
- **WHEN** `{}` を送る
- **THEN** `fed_at` が受信時刻、`device` と `fw_version` が `unknown`、`battery_v` と `diag` が空欄の行が追記される

#### Scenario: 版を送らない古い端末
- **WHEN** `fw_version` を含まない記録を送る
- **THEN** 400 にならず、`fw_version` が `unknown` の行が追記される

#### Scenario: 診断情報を送らない端末
- **WHEN** `diag` を含まない記録を送る
- **THEN** 400 にならず、`diag` が空欄の行が追記される

#### Scenario: 空の版
- **WHEN** `fw_version` を空文字で送る
- **THEN** 400 が返り、シートには何も書かれない

## ADDED Requirements

### Requirement: 診断情報を受け付けて残す
Webhook は、任意の項目 `diag`（1〜128 文字の文字列）を受け付け、その文字列をそのまま、シートの `diag` 列に書かなければならない (SHALL)。内容は検証しない（端末が作る `key=value` の並びを前提にするが、形式の違いで記録を断らない）。空文字や 128 文字を超える値、文字列でない値は、400 で断る。

#### Scenario: 診断情報つきの記録
- **WHEN** `diag` が `q=2;wifi=3400;err=-11/5003` の記録を送る
- **THEN** 200 が返り、`diag` の列にその文字列がそのまま書かれる

#### Scenario: 形式が違う診断情報
- **WHEN** `diag` が `hello` の記録を送る
- **THEN** 200 が返り、`diag` の列に `hello` が書かれる

#### Scenario: 長すぎる診断情報
- **WHEN** `diag` が 129 文字の記録を送る
- **THEN** 400 が返り、シートには何も書かれない

#### Scenario: 空の診断情報
- **WHEN** `diag` を空文字で送る
- **THEN** 400 が返り、シートには何も書かれない
