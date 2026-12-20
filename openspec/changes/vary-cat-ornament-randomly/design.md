# Design

## Context

猫の絵は、今は `src/cat_icon.h` の `kCatIcon`（28×28、1bit、XBM形式）1つだけで、`src/display_epd.cpp` の `render_feeding_display` が `drawXBitmap` で描いている。位置・大きさ・表示条件（記録があるときだけ）は [#56](https://github.com/kuchida1981/neko-meshi-logger/issues/56) で決めたもので、本変更では変えない（proposal.md 参照）。

`render_feeding_display` は1回の起動（電源ボタン押下）で1〜2回呼ばれる（`src/main.cpp`）。記録した直後に1回、送信後に「未送信」の印の有無が変わったときだけもう1回。どちらも実際に画面へ絵を描く。一方、5分以内の押し直し（押し間違い）は `should_draw` が偽になり、どちらの回も呼ばれない。

端末は押すたびに `M5.Power.powerOff()` で完全に電源を切る（CoreInk はディープスリープではなく電源断）ので、RAM 上の状態は次の起動に残らない。記録時刻などの状態は `src/storage.cpp` 経由で NVS（Flash、`Preferences` ライブラリ）に保存しており、電源が切れても残る。「直前に表示した絵」を電源断をまたいで覚えるには、これと同じ仕組みを使う必要がある。

## Goals / Non-Goals

**Goals:**
- 絵のデータを複数種類に増やし、描画のたびにランダムに1つを選ぶ。
- 「直前に実際に表示した絵」を選ばない制約を、電源断をまたいで守る。
- 乱数生成以外の選択ロジック（直前を除く）は、既存の `lib/feeding_logic` の作り（ハードウェアに依存しない純粋関数＋ユニットテスト）にそろえる。

**Non-Goals:**
- 経過時間や給餌状態に応じた絵の切り替え（proposal.md の通り、電池消費への影響を懸念して見送る）。
- 絵の種類数を設定で変えられるようにすること（固定個数でよい）。
- 位置・大きさ・表示条件（記録の有無）の変更。

## Decisions

### 選択ロジックは `lib/feeding_logic` に純粋関数として置き、乱数は呼び出し側（`main.cpp`）が渡す
既存の `evaluate_boot` などと同じ形（ハードウェアを直接触らず、入力を受け取って結果を返す）にそろえ、`test/test_feeding_logic` でユニットテストできるようにする。

```cpp
// lib/feeding_logic/include/feeding_logic.h に追加
// previous_index が範囲外（初回など、まだ何も表示していない印）のときは、
// 除外なしで icon_count 個から選ぶ。icon_count <= 1 のときは常に 0。
int pick_cat_icon_index(int previous_index, int icon_count, uint32_t random_value);
```

実装は、`previous_index` が有効な範囲内で `icon_count >= 2` のとき、`icon_count - 1` 個（直前を除いたもの）から `random_value` で1つ選び、直前の番号以上なら1つ繰り上げる。

- 代替: 「直前と同じなら再抽選する」ループにする。乱数源が偏っていても無限ループにならない今の式のほうが、組み込みで扱いやすい。採らない。

乱数そのものは ESP32 の `esp_random()`（ハードウェア乱数源、Wi-Fi 接続前でも使える）を `main.cpp` から渡す。`display_epd.cpp` や `lib/feeding_logic` は乱数生成に関与しない。

### 「直前に表示した絵」の番号は NVS に保存する
`src/storage.h` / `src/storage.cpp` に、既存の `last_epoch` 等と同じ要領で、選んだ絵の番号を保存・読込する関数を足す（`include/config.h` に新しい NVS キーを1つ追加）。未保存（初回起動、またはアップデート直後でキーがまだない）は「直前なし」を表すセンチネル値として扱い、除外なしで選ぶ。

- 代替: RTC メモリに持つ。CoreInk は押すたびに完全に電源が切れるため、RTC メモリ（ディープスリープ中のみ保持）は使えない。採らない。

### 選択と保存は、絵を実際に描くたびに行う
`main.cpp` で `render_feeding_display` を呼ぶ直前に、`DisplayText.has_record` が真のときだけ、保存済みの番号を読み、新しい番号を選び、保存してから描画に渡す。1回の起動で2回描画するときは、2回目の「直前」は1回目に選んだ番号になる（起動をまたぐときと同じ扱いでよく、特別扱いを増やさずに済む）。

押し間違いで描画しない（`should_draw` が偽の）回は、選択も保存も行わない。加えて、`should_draw` が真でも `has_record` が偽の回（記録が1件もない状態で「時計未設定」を表示するときなど、絵を描かない回）も、選択・保存を行わない。どちらも「直前」は変わらない。絵を描かない回まで選び直すと、「直前に実際に表示した絵」という仕様の定義とずれるうえ、NVSへの書き込みが余計に増える。

- 代替: 起動（電源ボタン押下）ごとに1回だけ選ぶ。1回の起動で2回描くケース（送信後に印が変わって描き直す）で2回目が「直前＝1回目」のまま変わらず、同じ絵が一瞬のうちに2回連続で出てしまう。描画のたびに選ぶほうが、仕様（直前に実際に表示した絵を連続させない）に素直に合う。

### `cat_icon.h` は、固定個数のビットマップ配列にする
絵の個数は4種類とする（1bit・28×28のXBMのまま、1つあたり約100バイトなので、増やしてもROMへの影響は小さい）。絵ごとに `kCatIcon0`〜`kCatIcon3` のような個別の `const uint8_t` 配列を定義し（既存の `kCatIcon` と同じ形）、それぞれに元の `static_assert`（配列の大きさが `kCatIconRowBytes * kCatIconHeight` と一致すること）を付ける。そのうえで `const uint8_t* kCatIcons[kCatIconCount] = {kCatIcon0, kCatIcon1, kCatIcon2, kCatIcon3}` のようなポインタの配列にまとめ、`display_epd.cpp` は渡された番号で `kCatIcons[index]` を選んで、今と同じ `drawXBitmap` で描く。`kCatIcons` の要素はポインタなので、サイズの `static_assert` は個々の `kCatIcon0` 等に対して行い、`kCatIcons` 自体には行わない（`sizeof(kCatIcons[i])` はポインタのサイズにしかならない）。

- 代替: 絵ごとに大きさを変える。位置計算が絵ごとに変わり複雑になるだけでなく、[#56] で決めた「時刻の位置を動かさない」制約との整合も取りにくい。全て28×28に揃える。
- 4種の具体的な図柄は、[#56] のときと同様に実機で見ながら決める（tasks.md に実機確認を置く）。

### `DisplayText` は変えず、絵の番号は `render_feeding_display` の別引数で渡す
`feeding::format_display` は時刻や印の文字列だけを組み立てる既存の純粋関数で、絵の選択（乱数・NVS）とは関心が別なので触らない。`render_feeding_display(const feeding::DisplayText&, int cat_icon_index)` のように、選んだ番号だけを別引数で渡す。

## Risks / Trade-offs

- [新しい図柄（4種）が28×28・1bitの電子ペーパーで見分けられない] → [#56] のときと同様、実機で見て、潰れるなら図柄を単純にする。tasks に実機確認を置く。
- [保存されている絵の番号が、ビットマップの個数を変えた後のアップデートなどで範囲外になる] → `display_epd.cpp` 側で描画直前に範囲内へ丸める（範囲外なら0番目を描く）。選択ロジック（`pick_cat_icon_index`）自体は正しい `icon_count` を渡される前提のままにする。
- [乱数生成・NVSへの1回の書き込みが増える分、描画や電池の消費が増える] → 乱数生成は一瞬で、NVSへの書き込みは既存の `last_epoch` などと同様に押すたびに起きているものと同程度の量が1つ増えるだけなので、無視できると見ている。[#56] のときと同様、実機で体感を確かめる。
