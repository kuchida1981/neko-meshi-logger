# Design

## Context

- PlatformIO (`coreink` 環境は Arduino / ESP32、`native` 環境は単体テスト用)。現状、版を持つ仕組みはなく、`-D` のビルドフラグは `platformio.ini` に静的に書かれているだけ。
- 設計の原本は `docs/design.md`。版の決め方はそちらにも追記して揃える。
- webhook の `schema/cat-feeding-event.schema.json` は `additionalProperties: false`。受け側が同じスキーマで検証していれば、項目を足すと 400 で記録が捨てられる (`main.cpp` は 400 を「捨てる」扱い)。
- 動機は proposal.md を参照。

## Goals / Non-Goals

**Goals:**
- 版の元をタグ 1 か所にする (手書きの版定数を持たない)。
- 版が決められない環境でもビルドを壊さない。

**Non-Goals:**
- webhook ペイロードへの版の追加 (下記の決定を参照)。
- e-paper 画面への版の表示。
- タグ push 時の CI によるバイナリの自動添付 (別の change で扱う)。

## Decisions

### 1. `extra_scripts = pre:` で `-DFW_VERSION` を注入する
`coreink` 環境にだけ、`pre:` の Python スクリプトを追加する。スクリプトは `git describe --tags --dirty --always` ではなく **`--tags --dirty`** を実行し、成功した出力を `FW_VERSION` の文字列リテラルとして `CPPDEFINES` に追加する。失敗 (タグなし・git なし・非ゼロ終了) のときは `"unknown"` を使う。
- 代替: `platformio.ini` の `build_flags` に `!git describe ...` を書く。簡単だが、失敗時のフォールバックを書けず、`build_flags` がシェル依存になる。→ 不採用。
- 代替: 手書きの `version.h`。タグと二重管理になり、更新漏れが起きる。→ 不採用。
- `--always` を付けない理由: タグがないときにコミットハッシュだけが版になるのを避け、「タグ未設定」を `unknown` で明示するため。

### 2. 版のフォールバックはコード側でも持つ
`FW_VERSION` が未定義でもコンパイルできるよう、`#ifndef FW_VERSION` で `"unknown"` を定義する (置き場所は `include/` の小さなヘッダ)。`native` 環境にはスクリプトを適用しないため、native のビルドとテストは版に依存しない。

### 3. 版は webhook のペイロードに載せない
スキーマが `additionalProperties: false` で、受け側の更新と同時でないと記録が 400 で失われる。互換を保つため、今回は載せない。端末の版はシリアルログで確認できれば足りる。載せる場合は、スキーマと受け側を先に更新する別の change とする。

### 4. 起動ログの形式
`setup()` の `Serial.begin` 直後に `[boot] version=<FW_VERSION>` を 1 行出す。既存のログ接頭辞 (`[boot]` `[power]` `[queue]`) に合わせる。

## Risks / Trade-offs

- [shallow clone (CI など) ではタグが取れず `unknown` になる] → 今回の CI は native テストのみで版を使わない。バイナリを配布する段階で `fetch-depth: 0` を使う (別の change)。
- [`-dirty` の版が現場に出回る] → リリースは必ずタグ付きのクリーンな作業ツリーからビルドする、とリリース手順に書く。
- [PlatformIO の `CPPDEFINES` で文字列リテラルのクォートが崩れる] → 実機ビルドで `Serial` 出力を確認する (tasks.md)。

## Migration Plan

- 既存の端末には影響しない (送信内容の変更なし)。次に書き込んだ版から起動ログに版が出る。
- ロールバックは、`extra_scripts` の行を外せば、`unknown` の版で従来どおりビルドできる。
