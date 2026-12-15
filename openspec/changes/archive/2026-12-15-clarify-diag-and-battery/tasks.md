# Tasks

## 1. スペックとドキュメント

- [x] 1.1 `feeding-webhook` の「省略された項目を補う」に、`battery_v` の省略時の値（`0`）を書く
- [x] 1.2 `feeding-send` の「診断情報を最初の1件に付けて送る」に、`q` が今回の記録を含むことと、`err` のコードの例を書く
- [x] 1.3 `docs/design.md` の `battery_v` の説明に、省略時にシートへ入る値を書く
- [x] 1.4 `openspec validate clarify-diag-and-battery --strict` が通る

## Workflow follow-up

- レビュー後に change をアーカイブする。
- アーカイブ後に、`openspec/specs/feeding-webhook` と `feeding-send` が更新されていることを確認する。
