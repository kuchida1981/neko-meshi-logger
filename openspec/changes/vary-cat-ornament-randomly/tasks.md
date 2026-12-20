# Tasks

## 1. 選択ロジック（純粋関数）

- [ ] 1.1 `lib/feeding_logic/include/feeding_logic.h` と `lib/feeding_logic/src/feeding_logic.cpp` に `pick_cat_icon_index(previous_index, icon_count, random_value)` を追加する。`previous_index` が範囲外（初回を表すセンチネル、または `icon_count` を変えた直後などの不正な値）のときは除外なしで選び、`icon_count <= 1` のときは常に0を返す。`pio run -e coreink` と `pio run -e native` が通ることを確認する
- [ ] 1.2 `test/test_feeding_logic/test_main.cpp` にユニットテストを足す: (a) 直前の番号と異なる番号が返ること（複数の `random_value` で確認）、(b) 初回（センチネル）は全番号が候補になり得ること、(c) `icon_count == 1` では常に0になること、(d) `previous_index` が `icon_count` 以上の不正な値のときは除外なしで選ぶこと、(e) `icon_count <= 0` でも常に0を返すこと。`pio test -e native` が通ることを確認する

## 2. 猫の絵のデータ

- [ ] 2.1 `src/cat_icon.h` を、28×28・1bit・XBM形式のビットマップ4種類に変更する。各絵を `kCatIcon0`〜`kCatIcon3` のように個別の `const uint8_t` 配列として定義し、それぞれの大きさが `kCatIconRowBytes * kCatIconHeight` であることを配列ごとに `static_assert` で確かめる（`const uint8_t* kCatIcons[kCatIconCount]` へまとめたあとの要素はポインタなので、ポインタテーブル側では同じ検査はできない）。`pio run -e coreink` が通ることを確認する
- [ ] 2.2 追加した3種類の絵を、ASCIIアートに展開して目で確かめ、それぞれ猫にまつわる絵（顔・肉球・足あと・全身のシルエットなど）に見えること、既存の絵と見分けがつく図柄であることを確認する（確認用の一時スクリプトは、リポジトリに入れない）

## 3. 永続化（NVS）

- [ ] 3.1 `include/config.h` に、直前に表示した絵の番号を保存するNVSキーを1つ追加する
- [ ] 3.2 `src/storage.h` / `src/storage.cpp` に、絵の番号の読込・保存関数を追加する。未保存時は「直前なし」のセンチネル値を返す。`pio run -e coreink` が通ることを確認する

## 4. 描画

- [ ] 4.1 `src/display_epd.h` / `src/display_epd.cpp` の `render_feeding_display` に、描く絵の番号を渡す引数を追加する。番号が `kCatIconCount` の範囲外なら0番目に丸めてから `drawXBitmap` で描く。`has_record` が偽のときは描かない（変更なし）。`pio run -e coreink` が通ることを確認する
- [ ] 4.2 位置・大きさの計算（画面左端から8ピクセル、時刻の中央の高さ）が変わっていないことをコードの読み直しで確認する

## 5. 配線（main.cpp）

- [ ] 5.1 `src/main.cpp` で、`render_feeding_display` を呼ぶ箇所（記録直後・送信後の描き直し）それぞれの直前に、`format_display` が返す `DisplayText.has_record` が真のときだけ、保存済みの番号を読み、`esp_random()` の値と `pick_cat_icon_index` で新しい番号を選び、保存してから描画に渡す。`should_draw` が偽（押し間違い）のときに加え、`should_draw` が真でも `has_record` が偽（記録が1件もない状態での「時計未設定」描画など、絵を描かない回）のときも、選択も保存もしない。`pio run -e coreink` が通ることを確認する
- [ ] 5.2 1回の起動で2回描画するケース（送信後に印が変わって描き直す）で、2回目の選択が1回目に選んだ番号を「直前」として扱うことをコードの読み直しで確認する

## 6. 実機での確認

- [ ] 6.1 実機に書き込み、4種類それぞれが電子ペーパーで潰れず見分けられることを目で確かめる。見分けられなければ図柄を単純にして 2.1 に戻る
- [ ] 6.2 電源ボタンを複数回押し、表示される絵が直前と連続しないこと（毎回同じ絵にならないこと）を目で確かめる
- [ ] 6.3 電源ボタンを押したあと電源が切れるのを待ってから次を押し、電源断をまたいでも直前の絵が連続して選ばれないことを確かめる
- [ ] 6.4 5分以内の押し間違いでは画面が描き直されず、次の正しい押下で選ばれる絵が、押し間違いの前に表示されていた絵と連続しないことを確かめる（押し間違いの前後で「直前」が変わっていないことの確認）
- [ ] 6.5 初回起動（記録なし）で絵が出ないことを確かめる
- [ ] 6.6 描画にかかる時間が、変更前と体感で変わらないことを確かめる

## 7. ドキュメント

- [ ] 7.1 `docs/design.md` の猫の絵の記述を、複数種類からランダムに選ぶ内容に更新する。記載が実装と一致することを読み合わせて確かめる
