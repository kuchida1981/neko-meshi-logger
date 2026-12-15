# Proposal

## Why

n8n の Google Sheets への追記は、数秒かかることがある（2026-12-15 の実測で 5.49 秒）。いまは追記のあとに 200 を返すので、端末の 1 回の POST のタイムアウト（5 秒）を超えると、記録が届いているのに端末は失敗と判断し、次の押下で同じ記録を再送する。結果、シートに重複した行ができた（#32）。

Google API の呼び出しは、こちらの都合と関係なく、いつでも遅れたり失敗したりしうる。端末の送信成功を、n8n の処理時間に依存させないようにする。

## What Changes

- Webhook は、認証とスキーマ検証を通したら、Sheets への追記を待たずに 200 を返す。
- 200 を返したあとで追記に失敗した記録は、端末から再送されない。そのため、失敗したら Discord に通知し、記録の内容（`fed_at`、`device`、`battery_v`、`fw_version`）を残す。手で追記できるようにするため。
- Google Sheets と Discord のノードは、失敗したら 3 回まで再試行する（200 を返したあとの処理なので、端末の待ち時間には影響しない）。
- 追記に成功したときの Discord 通知（「ごはんをあげたよ」）と電池チェックは、追記のあとのままにする。
- ファームウェアの変更はない。

## Capabilities

### New Capabilities
<!-- なし -->

### Modified Capabilities
- `feeding-webhook`: 200 を返す時点を、追記の前にする。追記に失敗したときの通知を足す。

## Impact

- n8n のワークフロー `Cat Feeding Log`: `Respond OK` を `Append Feeding Row` の前に移し、`Append Feeding Row` のエラー出力から失敗通知の Discord ノードをつなぐ。
- `openspec/specs/feeding-webhook`、`docs/design.md`（n8n の流れ図と説明）。
- 端末と `schema/cat-feeding-event.schema.json` の変更なし。`feeding-send` の「届いたか分からない記録は再送する」は変えない（通信断による重複は、これまでどおり起こりうる）。
- 範囲外: 重複排除（`fed_at` + `device`、イベント ID）、端末のタイムアウト値の変更。
