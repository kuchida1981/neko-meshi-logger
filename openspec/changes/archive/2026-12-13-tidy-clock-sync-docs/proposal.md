# Proposal

## Why

Phase 2 で、記録して送るたびに、送信のついでに NTP で時計を合わせるようになった。そのため、「14日ごとに時刻を合わせ直す」という決まりは、押下のたびの合わせ直しに包含され、読み手には二重に見える。また、`feeding-record` の「記録後は電源を切る」は、送信を含めずに書かれている。ドキュメントを点検して見つかった食い違いを、実装（実機で確認済み）に合わせて揃える。

## What Changes

- `device-clock`: 「一定日数ごとに時刻を合わせ直す」の要件を削除する。時刻合わせは、「時計が信用できないとき」と「送信でつないだとき」の2つにする
- `device-clock`: 「それ以外では Wi-Fi を使わない」から、N日の条件を外す
- `device-clock`: 「送信でつないだときも時刻を合わせる」に、N日の前提を外し、送信のあとに合わせることを書く
- `feeding-record`: 「記録後は電源を切る」に、記録を送る処理を含める
- `feeding-sound` の Purpose に、送信の結果を知らせることを足す（要件は変えない）
- `docs/design.md`: 時計を合わせるときの一覧と、フローチャートの順序を直す
- `README.md`: 構成図のラベル、開発の節（「予定」、`secrets.h` の項目）、Phase の行の説明を直す

## Capabilities

### New Capabilities

なし

### Modified Capabilities

- `device-clock`: 「一定日数ごと」の要件を削除し、2つの要件から N 日の条件を外す
- `feeding-record`: 「記録後は電源を切る」に送信を含める

## Impact

- 挙動は変わらない。実装は、すでにこの spec のとおりに動いている（実機で、送信のたびに `[ntp] synced` が出ることを確認済み）
- コードは変えない。`kNtpResyncDays` と `decide_ntp_sync` の `kOptionalRefresh` は残る。送信のたびに合わせるため、結果は同じで、将来、送信を毎回の押下と切り離すときの枠として使える
