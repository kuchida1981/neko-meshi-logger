# Proposal

## Why

二度押し（5分以内の再押下）の音は 500Hz・800ms の長く低い音だが、実際に使うと聞こえづらい。CoreInk の内蔵ブザーは低い周波数ほど音量が出にくく、二度押しに気づけないと「記録された」と思い込んだままになる。「低い」ことで他の音と区別する設計が、聞こえやすさとぶつかっている (#11)。

## What Changes

- 二度押しの音を、高さではなく**音の形**で区別する。2000Hz から 1000Hz へ下がる 3 段の下降音（2000Hz・250ms → 1500Hz・250ms → 1000Hz・350ms、約 850ms）にする。
- 記録して送れた音（2000Hz・150ms を 1 回）と、未送信が残った音（同じ音を 3 回）は変えない。
- 設置場所で、現行の 3 音と案 A〜F を聞き比べ、聞こえづらい音がなかったうえで下降音を選んだ（試聴用ファームは #26）。

## Capabilities

### New Capabilities
<!-- なし -->

### Modified Capabilities
- `feeding-sound`: 「二度押しを音で知らせる」の要件を、「長く低く」から「下降する音」に変える。

## Impact

- `openspec/specs/feeding-sound/spec.md`: 要件と、そのシナリオ。
- `include/config.h`: 二度押しの音の定数 (`kBeepIgnoredHz` / `kBeepIgnoredMs`) を 3 段の列に置き換える。
- `src/buzzer.cpp`: 二度押しの鳴らし方。
- `docs/design.md`: 「長く低く」の記述 3 箇所。
- webhook の送信内容、判定ロジック (`lib/feeding_logic`) の変更なし。
