# ブザー音の試聴用ファームウェア (#11)

本番ファームウェアではない。二度押しの音の候補を、設置場所で聞き比べるための一時的なもの。

- NVS と RTC には触れない。最後の給餌時刻・未送信キューは、書き込んでも消えない
- 画面に候補の一覧を出す。サイドボタン (または BtnA) で次、BtnB で前、BtnC で音量を切り替え、そのたびに鳴らす

## 試聴する

```bash
.venv/bin/pio run -e coreink-sound-audition -t upload
```

## 運用に戻す (必ず行う)

試聴中は給餌の記録も送信もされない。終わったらすぐ、運用中の版のタグで書き込み直す。

```bash
git checkout 0.2.1                      # 運用していた版のタグ (起動ログの [boot] version= で確認)
pio run -e coreink-release -t upload
# 起動ログに [boot] version=0.2.1 と出ることを確認する
```

`include/secrets.h` は書き込み元のパソコンにあるものを使う。`pio run -t upload` は NVS 領域を消さない。`erase` は実行しない。
