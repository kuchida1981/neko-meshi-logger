# Proposal

## Why

実際の動きとスペックに、2 つの食い違いと不足がある。

- `battery_v` を省略した記録は、シートの `battery_v` 列に、空欄ではなく `0` が入る（n8n の列の型が数値のため）。実機は電圧が取れたときしか `battery_v` を送らず、電池の範囲（2.5〜4.5V）の外にある `0` は電圧不明と読める。現状の動きを仕様とする。スペックと `docs/design.md` は「空欄」と書いており、食い違っている。
- `diag` の `q`（今回の記録を含む件数）と、`err` のコードの意味（`-11` など）は、`docs/design.md` にだけ書いてあり、スペックには書いていない。

## What Changes

- `feeding-webhook`: `battery_v` がないとき、シートには `0`（電圧不明）が入る、とする。
- `feeding-send`: `q` は今回の記録を含む件数、`err` のコードの例（`-11` は応答が間に合わなかった）を、要件に明記する。
- `docs/design.md`: `battery_v` の省略時の値を書く。
- ファームウェア、n8n、スキーマの変更はない。

## Capabilities

### New Capabilities
<!-- なし -->

### Modified Capabilities
- `feeding-webhook`: `battery_v` の省略時の値。
- `feeding-send`: `diag` の `q` と `err` の説明。

## Impact

- `openspec/specs/feeding-webhook`、`openspec/specs/feeding-send`、`docs/design.md`。
- 動きの変更はない。
