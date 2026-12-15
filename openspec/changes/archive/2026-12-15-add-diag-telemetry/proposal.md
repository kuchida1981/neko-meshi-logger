# Proposal

## Why

#32 では、重複の原因を「n8n の実行が 5.9 秒かかり、端末が 5 秒で切り上げた」と推測するしかなかった。端末が何を受け取ったかは、シリアルログをつながないと分からない。冷蔵庫に置いた端末の状態（Wi-Fi の調子、未送信の溜まり具合、前回の失敗）を、USB をつながずに、シートで後から確認できるようにする（#23）。

Cloud Logging までは要らない。既存の給餌記録の POST に、短い診断の文字列を相乗りさせ、シートの `diag` 列に残す。

## What Changes

- 給餌記録の JSON に、任意の項目 `diag`（文字列、1〜128 文字）を足す。
  - `q=<n>`: 送信前の未送信件数
  - `wifi=<ms>`: Wi-Fi の接続にかかった時間
  - `err=<code>/<ms>`: 前回の起動での、送信の失敗とその所要時間。端末が NVS に控えておき、次に送れたときに付ける
  - 例: `q=2;wifi=3400;err=-11/5003`
- `diag` は、1 回の送信で最初の 1 件にだけ付ける。値が取れない項目は、項目ごと省略する。
- n8n は `diag` を受け付け、シートの最後の列 `diag` に書く。省略されたら空欄にする。
- 失敗の記録は、失敗したときだけ NVS に書く。送れて 200 が返ったら消す。

## Capabilities

### New Capabilities
<!-- なし -->

### Modified Capabilities
- `feeding-webhook`: `diag` を受け付けて、シートの列に残す。
- `feeding-send`: 最初の 1 件に `diag` を付ける。失敗を控えて、次に送れたときに届ける。

## Impact

- `schema/cat-feeding-event.schema.json`: `diag` を足す。
- n8n のワークフロー `Cat Feeding Log`: `Validate Payload`（`diag` の検証）と `Append Feeding Row`（列の追加）。シートの最後に列 `diag` を足す。
- 端末: `lib/feeding_logic`（`diag` の組み立て、JSON への追加）、`src/storage.*`（失敗の記録）、`src/clock_sync.*`（Wi-Fi の接続時間）、`src/main.cpp`。
- `docs/design.md`、`README.md` の送信データの説明。
- ファームウェアの更新が要る（0.4.0 で出す）。ロールアウトは、n8n とシートが先、端末があと。
- 範囲外: Cloud Logging への出力、NTP の結果・RSSI・リセット理由（困ってから足す）、診断項目の増加。
