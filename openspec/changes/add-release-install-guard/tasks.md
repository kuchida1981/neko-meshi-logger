# Tasks

## 1. リリース環境とガード

- [ ] 1.1 `scripts/fw_version.py` に、版が `^\d+\.\d+\.\d+$` に合うかを判定する関数を追加し、`0.2.0` は合い、`0.2.0-3-g1a2b3c4` `0.2.0-dirty` `0.2.0-rc1` `unknown` `v0.2.0` は合わないことを、PlatformIO の外から呼んで確認する
- [ ] 1.2 `platformio.ini` に `[env:coreink-release]` (`extends = env:coreink`、`custom_require_release = yes`) を追加し、`scripts/fw_version.py` が `custom_require_release` の真のときだけ、合わない版でメッセージ (決まった版と、受け付ける形) を出して `env.Exit(1)` することを確認する。未コミットの変更がある状態で `pio run -e coreink-release` が失敗し、メッセージに版が出て、コンパイルが始まらないこと
- [ ] 1.3 一時的なローカルタグ (例 `9.9.9`、push しない) を現在のコミットに付けたクリーンな作業ツリーで、`pio run -e coreink-release` が成功し、バイナリに `9.9.9` が入っていることを確認して、タグを削除する。同じ状態で `pio run -e coreink` が従来どおり成功し、`-dirty` の状態でも成功すること
- [ ] 1.4 `pio test -e native` が成功し、`.github/workflows/ci.yml` が変わっていないことを確認する

## 2. ドキュメント

- [ ] 2.1 `docs/design.md` の「ファームウェアの版」に、実運用の手順 (タグを打つ → そのタグをチェックアウト → `pio run -e coreink-release -t upload` → 起動ログの版を確認) と、調査・デバッグの手順 (`coreink`)、配布用バイナリを作らない理由を追記し、記述したコマンドが手元でそのまま動くことを確認する

## Workflow follow-up

- PR #12 のマージ後に、`main` から実装用のブランチを切る (または PR #12 のブランチに積む)。
- レビュー後に change をアーカイブし、`openspec/specs/release-install/` が作られていることを確認する。
- 初めての実運用の書き込み (`0.2.0` など) で、実機の起動ログの版を確認する。
