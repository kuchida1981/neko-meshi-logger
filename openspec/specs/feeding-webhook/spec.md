# feeding-webhook Specification

## Purpose

冷蔵庫の端末から送られた給餌の記録を n8n の Webhook で受け取り、検証したうえで、後から見返せるログとして Google Spreadsheet に残す。

## Requirements

### Requirement: 秘密のヘッダーで認証する
Webhook は、`POST /webhook/cat-feeding` を受け付け、正しい値の `x-api-key` ヘッダーを持たないリクエストを 403 で拒否しなければならない (SHALL)。応答の本文は JSON ではないので、呼び出し側はステータスコードで判断する。

#### Scenario: キーがないリクエスト
- **WHEN** `x-api-key` ヘッダーなしで送る
- **THEN** 403 が返り、シートには何も書かれない

#### Scenario: キーが違うリクエスト
- **WHEN** 誤った値の `x-api-key` を付けて送る
- **THEN** 403 が返り、シートには何も書かれない

### Requirement: スキーマに合わないデータを断る
Webhook は、本文が `schema/cat-feeding-event.schema.json` に合わないとき、400 と `{"ok":false,"errors":[...]}` を返さなければならない (SHALL)。このときシートに書いてはならない (MUST NOT)。

#### Scenario: 型が違う
- **WHEN** `battery_v` を文字列の `"3.92"` で送る
- **THEN** 400 が返り、`errors` に理由が入る

#### Scenario: 知らない項目がある
- **WHEN** `received_at` を付けて送る
- **THEN** 400 が返り、シートには何も書かれない

#### Scenario: 空の値
- **WHEN** `battery_v` を `null` や空文字で送る
- **THEN** 400 が返る

### Requirement: 受け付けた記録をシートに追記する
Webhook は、受け付けたデータを Google Spreadsheet に1行追記し、200 と `{"ok":true}` を返さなければならない (SHALL)。列は `fed_at`、`received_at`、`device`、`battery_v`、`fw_version` とする。`fed_at` と `received_at` は日本時間の `yyyy-MM-dd HH:mm:ss` で書く。

#### Scenario: すべての項目があるとき
- **WHEN** `{"fed_at":"2026-12-11T00:57:49+09:00","device":"hogoe","battery_v":3.92,"fw_version":"0.3.0"}` を送る
- **THEN** `fed_at` が `2026-12-11 00:57:49`、`fw_version` が `0.3.0` の行が追記され、`received_at` には受信時刻が入る

#### Scenario: 後から届いた記録
- **WHEN** 受信時刻より前の `fed_at` を持つ記録を送る
- **THEN** `fed_at` は押した時刻のまま記録される

#### Scenario: 開発中の版
- **WHEN** `fw_version` が `0.2.1-3-g1a2b3c4-dirty` や `unknown` の記録を送る
- **THEN** 断らずに受け付け、その文字列がそのまま `fw_version` の列に書かれる

### Requirement: 省略された項目を補う
Webhook は、`fed_at` がないときは受信時刻を、`device` と `fw_version` がないときは `unknown` を使わなければならない (SHALL)。`battery_v` がないときは空欄にする。

#### Scenario: 空のオブジェクト
- **WHEN** `{}` を送る
- **THEN** `fed_at` が受信時刻、`device` と `fw_version` が `unknown`、`battery_v` が空欄の行が追記される

#### Scenario: 版を送らない古い端末
- **WHEN** `fw_version` を含まない記録を送る
- **THEN** 400 にならず、`fw_version` が `unknown` の行が追記される

#### Scenario: 空の版
- **WHEN** `fw_version` を空文字で送る
- **THEN** 400 が返り、シートには何も書かれない

### Requirement: 重複を判定しない
Webhook は、時刻が近い記録や同じ内容の記録が届いても、受け付けたものをすべて追記しなければならない (SHALL)。5分以内の押し間違いは端末側で除く。

#### Scenario: 5分以内の2件
- **WHEN** `fed_at` が3分違いの2件を送る
- **THEN** 2行が追記される
