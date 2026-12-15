# Tasks

## 1. n8n ワークフロー

- [x] 1.1 変更前のワークフローの内容を控える（戻せるように、バージョンを確認しておく）
- [x] 1.2 `Is Payload Valid`（true）→ `Respond OK` → `Append Feeding Row` の順につなぎ直す。400 の経路は変えない
- [x] 1.3 `Append Feeding Row` に `onError: continueErrorOutput` を設定し、エラー出力に、記録の内容（`fed_at`、`device`、`battery_v`、`fw_version`）を含む Discord の失敗通知を足す。ホスト名や ID を、このリポジトリに書かない
- [x] 1.4 Google Sheets と Discord のノードに `retryOnFail`（3 回、間隔 3 秒）を設定する
- [x] 1.5 `Notify Fed` と `Is Battery Low` が、追記が成功したときだけ動くことを確認する
- [x] 1.6 検証して公開する

## 2. 動作の確認

- [x] 2.1 `device` を `dev` にしたテスト送信で、200 が返り、行が追記され、「ごはんをあげたよ」の通知が届くことを確認する。確認後、テスト行を消す
- [x] 2.2 （省略）追記を失敗させた確認は行わない。再試行を設定してあり、失敗する可能性が低いため、実際に失敗したときに通知の内容を確認する
- [x] 2.3 実行履歴で、200 が追記より前に返っていることを確認する
- [x] 2.4 不正なペイロードで 400 が返り、シートに書かれないこと、キーなしで 403 が返ることを確認する

## 3. ドキュメント

- [x] 3.1 `docs/design.md` の n8n の流れ図と説明を、新しい順序（検証 → 200 → 追記、失敗は通知）に直す
- [x] 3.2 `docs/design.md` の失敗時の動きの表に、n8n の動きの変更を反映する

## Workflow follow-up

- 変更の動作を確認したあと、#32 にコメントして閉じる。
- レビュー後に change をアーカイブし、`openspec/specs/feeding-webhook/` が更新されていることを確認する。
