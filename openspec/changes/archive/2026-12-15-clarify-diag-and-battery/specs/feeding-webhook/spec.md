# Spec Delta

## MODIFIED Requirements

### Requirement: 省略された項目を補う
Webhook は、`fed_at` がないときは受信時刻を、`device` と `fw_version` がないときは `unknown` を使わなければならない (SHALL)。`battery_v` がないときは、シートの列に `0`（電圧不明。電池の範囲 2.5〜4.5V の外なので、実測値と区別できる）が入る。`diag` がないときは空欄にする。

#### Scenario: 空のオブジェクト
- **WHEN** `{}` を送る
- **THEN** `fed_at` が受信時刻、`device` と `fw_version` が `unknown`、`battery_v` が `0`、`diag` が空欄の行が追記される

#### Scenario: 版を送らない古い端末
- **WHEN** `fw_version` を含まない記録を送る
- **THEN** 400 にならず、`fw_version` が `unknown` の行が追記される

#### Scenario: 診断情報を送らない端末
- **WHEN** `diag` を含まない記録を送る
- **THEN** 400 にならず、`diag` が空欄の行が追記される

#### Scenario: 空の版
- **WHEN** `fw_version` を空文字で送る
- **THEN** 400 が返り、シートには何も書かれない
