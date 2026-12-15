<div align="center">

<img src="docs/assets/logo.jpg" alt="neko-meshi-logger 猫メシロガー" width="720">

**冷蔵庫に貼った M5Stack CoreInk で、猫にごはんをあげた時刻を残す小さな端末。**

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-M5Stack%20CoreInk-orange)
![Framework](https://img.shields.io/badge/PlatformIO-Arduino-f5822a)

**日本語** | [English](README.en.md)

</div>

---

<div align="center">
<img src="docs/assets/device.jpg" alt="冷蔵庫に貼った CoreInk。画面に最後にごはんをあげた時刻が出ている" width="320">
<br>
<sub>実際に冷蔵庫に貼っている端末</sub>
</div>

## 特徴

- 🐱 **見るだけで分かる**: 最後にごはんをあげた時刻と、その前の時刻が画面に出る。確認のためにボタンは押さない
- 🔋 **電池に優しい設計**: e-ink は表示を保つのに電力を使わない。普段は電源オフで、側面ボタンの長押しで起動する
- 🛡️ **二重記録を防ぐ**: 5分以内の再押下は無視する。ボタン以外の起動では記録しない
- 📡 **送れなくても失われない**: 記録は端末の flash に残り、Wi-Fi が使えるときにまとめて送る
- 📒 **後から見返せる**: n8n 経由で Google Spreadsheet に記録する

## 目的

家では2人が猫にごはんをあげている。いちばんの目的は、片方があげた直後に、もう片方が気づかずにまたあげてしまうのを防ぐこと。

- 使い方: 画面を見る → ごはんをあげる → すぐに側面の電源ボタンを2〜3秒長押しする（短く押しただけでは反応しない）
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

    coreink -- "HTTPS" --> n8n --> sheets

    classDef device fill:#fff3e6,stroke:#f5822a,color:#222
    classDef cloud fill:#e8f6fd,stroke:#2f9bd6,color:#222
    class coreink device
    class n8n,sheets cloud
```

端末の flash を正しいデータとして扱う。n8n と記録先は、後から見返すためのログとして使う。

## ロードマップ

| Phase | 内容 | 状態 |
| --- | --- | --- |
| 1. 端末単体 | 押す → 記録 → 画面表示 → 電源オフ。5分以内の再押下は無視する。記録と二度押しはブザーで知らせる。ボタン以外の起動では記録しない。時計が信用できないときだけ NTP で合わせる。電池が少ないと「充電して」を出す | ✅ 実装済み・実機で確認済み（[add-feeding-button-standalone](openspec/changes/archive/2026-12-13-add-feeding-button-standalone/)）。電池の持ちなど、運用しながら確かめる項目は [#5](https://github.com/kuchida1981/neko-meshi-logger/issues/5) |
| 2. 送信 | n8n の Webhook に HTTPS で送る（押した時刻、端末名、電池電圧）。送るついでに NTP で時計も合わせる。未送信の記録は端末に保存して次回まとめて送り、画面に「未送信」を出す。ブザー1回は「送信できた」、3回は「未送信」になる | ✅ 実装済み・実機で確認済み（[add-feeding-send](openspec/changes/archive/2026-12-13-add-feeding-send/)）。実機で未確認の項目は [#7](https://github.com/kuchida1981/neko-meshi-logger/issues/7) |
| 2.5 診断と応答 | 端末の様子（未送信件数、Wi-Fi の接続時間、前回の失敗）を診断情報 `diag` として最初の1件に添えて送り、シートで後から確認できる。n8n は検証後すぐ 200 を返してから記録し、応答の遅れによる二重記録を防ぐ | ✅ 稼働中（0.4.0。[add-diag-telemetry](openspec/changes/archive/2026-12-15-add-diag-telemetry/)、[respond-before-append](openspec/changes/archive/2026-12-15-respond-before-append/)） |
| 3. n8n と記録先 | 秘密のヘッダーによる認証、データの検証、Google Spreadsheet への記録（[feeding-webhook](openspec/specs/feeding-webhook/spec.md)） | ✅ 稼働中 |
| 後で検討 | 誤って押した記録の取り消し、定期的に起こしての電池監視、記録先から最後の時刻を取ってくる流れ（端末が2台以上になったとき） | 💭 未定 |

各 Phase の細かい決定と要件は `openspec/` で管理している。

## 設計

設計の原本は [docs/design.md](docs/design.md)。処理の流れ、画面とブザー、送信データ、呼び出し方をまとめている。

## 開発

- ファームウェア: PlatformIO + Arduino + M5Unified
- Wi-Fi の認証情報、Webhook の URL、API キーは `include/secrets.h` に書く（雛形は `include/secrets.example.h`）。このファイルはリポジトリに含めない
- 仕様の管理: [OpenSpec](https://github.com/Fission-AI/OpenSpec)

基本のコマンド:

```bash
pio test -e native            # ロジックのユニットテスト（実機不要）
pio run -e coreink            # 開発ビルド
pio run -e coreink -t upload  # 開発用に書き込む（版の制約なし）
```

冷蔵庫に置く実運用の端末は、タグを打ってから `coreink-release` 環境で書き込む。手順は [docs/design.md の「端末への書き込み」](docs/design.md#端末への書き込み) を参照。

## ライセンス

[MIT License](LICENSE)
