# Tasks

## 1. 受け側（先に行う）

- [x] 1.1 `schema/cat-feeding-event.schema.json` に `diag`（文字列、`minLength: 1`、`maxLength: 128`）を足す
- [x] 1.2 変更前の n8n ワークフローの版を控える（戻せるように）
- [x] 1.3 シートの最後に列 `diag` を足す
- [x] 1.4 n8n の `Validate Payload` に `diag` の検証（任意、文字列、1〜128 文字）と、省略時の空欄を足す
- [x] 1.5 n8n の `Append Feeding Row` に列 `diag` を足し、公開する
- [x] 1.6 curl で確認する: `diag` つき、なし、長すぎる（129 文字）、空文字、形式が違う文字列。確認で足した行は消す

## 2. 端末

- [x] 2.1 `lib/feeding_logic`: `diag` を組み立てる関数（`q`、`wifi`、`err`、128 文字の上限、値がないものは省略）と、`build_event_json` への `diag` の追加。native テストを書く
- [x] 2.2 `lib/feeding_logic`: 最初の 1 件にだけ `diag` を付ける。`flush_queue` のテストで確認する
- [x] 2.3 `src/clock_sync.*`: `WifiSession` が接続にかかった時間を持つ
- [x] 2.4 `src/storage.*`: 失敗の控え（コードと所要時間）の読み書きと消去。書くのは失敗時だけ
- [x] 2.5 `src/main.cpp`: 失敗を控える、`diag` を組み立てる、200 のあとで控えを消す。Wi-Fi に接続できなかったときは `W` を控える
- [x] 2.6 `pio test -e native` と `pio run -e coreink` が通る

## 3. ドキュメントと確認

- [x] 3.1 `docs/design.md` の送信データ、シートの列、失敗時の動きに `diag` を反映する
- [x] 3.2 `coreink-release` で書き込み、実機で送信し、シートの `diag` に `q` と `wifi` が入ることを確認する
- [x] 3.3 （省略）Wi-Fi を切った状態で押して、次の送信の `diag` に `err=W/...` が入ることを確認する。実機の Wi-Fi を使えない状態にできないため行わない。`err` の組み立てと解釈は native テストで確認済み

## Workflow follow-up

- レビュー後に change をアーカイブする。
- 出来上がったら、マイルストーン 0.4.0 で `0.4.0` のタグを付け、#23 を閉じる。
