# neko-meshi-logger

冷蔵庫に貼った M5Stack CoreInk で、猫にごはんをあげた時刻を残す小さな端末。

## 目的

家では2人が猫にごはんをあげている。いちばんの目的は、片方があげた直後に、もう片方が気づかずにまたあげてしまうのを防ぐこと。

- 使い方: 画面を見る → ごはんをあげる → すぐに側面の電源ボタンを押す
- 確認するときは画面を見るだけ。確認のためにボタンは押さない
- 誰があげたかは区別しない

```
ごはん  12/08(火)
     13:43
その前  12/08 07:10
```

## 構成

```mermaid
flowchart LR
    subgraph fridge["冷蔵庫"]
        coreink["M5Stack CoreInk<br/>- ボタン → 記録<br/>- e-ink に時刻を表示<br/>- flash に保存<br/>- NTP で時刻合わせ"]
    end

    subgraph gcp["Google Cloud の VM"]
        n8n["n8n<br/>Webhook"]
    end

    sheets["Google Spreadsheet"]

    coreink -- "(Phase 2〜)" --> n8n --> sheets
```

端末の flash を正しいデータとして扱う。n8n と記録先は、後から見返すためのログとして使う。

## ロードマップ

| Phase | 内容 | 状態 |
| --- | --- | --- |
| 1. 端末単体 | 押す → 記録 → 画面表示 → 電源オフ。5分以内の再押下は無視する。ボタン以外の起動では記録しない。NTP は必要なときだけ使う。電池が少ないと「充電して」を出す | 実装中（[add-feeding-button-standalone](openspec/changes/add-feeding-button-standalone/)）。実機の確認は本体の到着待ち |
| 2. 送信 | n8n の Webhook に HTTPS で送る（押した時刻、端末名、電池電圧）。未送信の記録は端末に保存して次回まとめて送り、画面に「未送信」を出す | 未着手 |
| 3. n8n と記録先 | 秘密のヘッダーによる認証、データの検証、Google Spreadsheet への記録（[feeding-webhook](openspec/specs/feeding-webhook/spec.md)） | 稼働中 |
| 後で検討 | 誤って押した記録の取り消し、定期的に起こしての電池監視、記録先から最後の時刻を取ってくる流れ（端末が2台以上になったとき） | 未定 |

各 Phase の細かい決定と要件は `openspec/` で管理している。

## Webhook の呼び出し方

`POST /webhook/cat-feeding` に JSON を送り、`x-api-key` ヘッダーで認証する。ホスト名と API キーは、このリポジトリには書かない。

```bash
curl -v -XPOST \
    -H "x-api-key: $api_key" \
    -H "content-type: application/json" \
    -d '{"fed_at":"2026-12-11T00:57:49+09:00","device":"hogoe","battery_v":3.92}' \
    "https://$n8n_host/webhook/cat-feeding"
```

成功すると 200 で `{"ok":true}` が返り、シートに1行増える。

データの形は [schema/cat-feeding-event.schema.json](schema/cat-feeding-event.schema.json)。項目はすべて省略できる。

| 項目 | 内容 | 省略したとき |
| --- | --- | --- |
| `fed_at` | ボタンを押した時刻。オフセット付きの ISO 8601 | n8n の受信時刻 |
| `device` | 端末名（1〜32文字） | `unknown` |
| `battery_v` | 電池電圧（V）の数値、2.5〜4.5。測れなければ項目ごと省く（空文字や `null` は送らない） | 空欄 |

`{"battery_v":"3.92"}` のように型が違うもの、`received_at` のような知らない項目があるものは 400 になり、`errors` に理由が入る。シートには書かれない。

n8n は重複を判定しない。5分以内の押し間違いは端末側で除く。

## 開発

- ファームウェア: PlatformIO + Arduino + M5Unified（予定）
- Wi-Fi の認証情報は `include/secrets.h` に書く。このファイルはリポジトリに含めない
- 仕様の管理: [OpenSpec](https://github.com/Fission-AI/OpenSpec)
