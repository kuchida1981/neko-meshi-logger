# Proposal

## Why

現場で動いている端末がどの版のファームウェアかを、端末から知る手段がない。課題を「どの版で起きたか」で追い、Milestone ごとに修正を管理するには、端末自身が版を名乗れる必要がある。版の元は Git タグ (`0.1.0` など、`v` なしの SemVer) に一本化する。

## What Changes

- ビルド時に `git describe --tags --dirty` の結果を版として端末のファームウェアに埋め込む。
- 起動時にシリアルログへ版を出力する。
- タグも git も使えない環境では、版を `unknown` にしてビルドを通す。
- native テスト環境のビルドは、版の埋め込みに影響されず通ること。
- webhook のペイロードには版を載せない (`schema/cat-feeding-event.schema.json` が `additionalProperties: false` のため。理由は design.md)。

## Capabilities

### New Capabilities
- `firmware-version`: ファームウェアの版を Git タグから決め、端末の起動ログで確認できるようにする。

### Modified Capabilities
<!-- なし: 既存 capability の要件は変わらない -->

## Impact

- `platformio.ini`: `extra_scripts` の追加 (`coreink` 環境)。
- 新規: 版を決める PlatformIO 用スクリプト (`pre:`)。
- `src/main.cpp`: 起動ログへの 1 行追加。
- `docs/`: 版の決め方とリリース手順の追記。
- 外部依存の追加なし。webhook の送信内容の変更なし。
