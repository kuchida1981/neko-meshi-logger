# Tasks

## 1. ドキュメントを揃える

- [x] 1.1 `docs/design.md` の「時計を合わせるのは次のとき」から「14日以上たったとき」を外し、フローチャートの「Wi-Fiにつないで時計を合わせ、送信」を、実際の順序（送信のあとに時計を合わせる）に直す。確認: 原本と `device-clock` の spec に食い違いがない
- [x] 1.2 `README.md` の構成図のラベル（`(Phase 2〜)`）、開発の節（`予定`、`secrets.h` の項目）、Phase 1 と Phase 2 の行の NTP の説明を直す。確認: 現状の実装と食い違う記述がない
- [x] 1.3 `openspec/specs/feeding-sound/spec.md` の Purpose に、送信の結果を知らせることを足す。確認: `openspec validate --specs --strict` が通る

## 2. 確認

- [x] 2.1 `openspec validate tidy-clock-sync-docs --strict` と、`pio test -e native`、`pio run -e coreink` が通る。確認: コードを変えていないので、結果は変わらない
