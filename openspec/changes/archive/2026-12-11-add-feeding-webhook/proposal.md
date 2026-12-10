# Proposal

## Why

端末が送る給餌の記録を、後から見返せるログとして残したい。端末の送信（Phase 2）を作る前に、受け取る側とデータの形を決めておく。

## What Changes

- n8n の Webhook（ワークフロー名 `Cat Feeding Log`）で給餌の記録を受け取り、Google Spreadsheet に追記する
- 秘密のヘッダー `x-api-key` で認証する
- 受け付けるデータの形を `schema/cat-feeding-event.schema.json` に定義し、合わないデータは 400 で断る
- n8n では重複の判定をしない。5分以内の押し間違いは端末側だけで除く

## Capabilities

### New Capabilities

- `feeding-webhook`: 給餌の記録を受け取る Webhook の認証、データの形、記録の仕方、応答

### Modified Capabilities

（なし）

## Impact

- ワークフローは n8n 上で作成して公開済み。このリポジトリには、仕様とスキーマを置く
- 端末のファームウェアは変えない（送信は Phase 2）
