# Proposal

## Why

端末へのインストールには、実運用 (冷蔵庫に置く) と、調査・デバッグの2つがある。版は `git describe` から決まるが、今は `-dirty` や `-N-g…` の版でビルドした端末を、うっかり実運用に回しても誰も止めない。実運用の端末は、タグの付いたクリーンなコミットから作った版 (`0.2.0` の形) だけにしたい。

## What Changes

- 実運用向けのビルド環境 `coreink-release` を追加する。`coreink` を継承し、版が `MAJOR.MINOR.PATCH` (`v` なし) の形でなければ、ビルドを失敗させる (書き込みにも進まない)。
- 調査・デバッグ向けの `coreink` は変えない (版の制約なし)。
- `docs/design.md` の「ファームウェアの版」に、実運用と調査の書き込み手順を追記する。
- CI で配布用バイナリを Release に添付することはしない。バイナリに `secrets.h` の中身 (webhook の URL と API キー) が埋め込まれ、リポジトリが公開のため。理由は design.md に残す。

## Capabilities

### New Capabilities
- `release-install`: 実運用の端末に書き込むファームウェアは、リリースの版 (タグ付きのクリーンなコミット) であることを、ビルドの段階で保証する。

### Modified Capabilities
<!-- なし。firmware-version は add-firmware-version (PR #12) の archive 後に生まれる capability で、その要件は変えない -->

## Impact

- `platformio.ini`: `[env:coreink-release]` の追加。
- `scripts/fw_version.py`: 版の判定と、リリース環境でのビルド失敗 (PR #12 で追加されたファイルを拡張する)。
- `docs/design.md`: 手順の追記。
- **依存**: PR #12 (`add-firmware-version`) のマージ後に実装・マージする。
- CI の変更なし (CI は `coreink` と `native` のみ。タグなし・shallow clone では、リリース環境は通らない)。
