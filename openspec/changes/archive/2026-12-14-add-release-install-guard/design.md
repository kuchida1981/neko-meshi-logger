# Design

## Context

- PR #12 (`add-firmware-version`) で、`scripts/fw_version.py` が `git describe --tags --dirty` から版を決め、`-DFW_VERSION` で埋め込む。版は `0.2.0` (タグ付きのクリーン)、`0.2.0-3-g1a2b3c4` (タグより先)、`…-dirty` (未コミットの変更)、`unknown` のいずれか。
- `git describe --dirty` が見るのは追跡中のファイルの変更だけ。`include/secrets.h` (git 管理外) や `.pio/` は dirty の原因にならない。
- ファームウェアには `secrets.h` の中身 (webhook の URL と API キー) が埋め込まれる。リポジトリは公開。
- 動機は proposal.md を参照。

## Goals / Non-Goals

**Goals:**
- 実運用の端末に入る版を、タグ付きのクリーンなコミットからのものに限る。
- 調査・デバッグの自由度は下げない。

**Non-Goals:**
- 端末にどの版を入れたかの台帳 (複数台になってから検討する)。
- 同じ版で `secrets.h` の中身が違う場合の区別 (版は秘密の違いを表さない)。
- CI での実運用ビルド・配布 (下記の決定 3)。

## Decisions

### 1. 環境を分ける: `coreink-release` が `coreink` を継承する
`[env:coreink-release]` に `extends = env:coreink` と `custom_require_release = yes` を書く。ビルドの出力先は環境ごとに別 (`.pio/build/coreink-release/`) なので、調査用のビルドと混ざらない。
- 代替: 環境変数 (例 `RELEASE=1`) で切り替える。付け忘れると、制約なしで通ってしまう。環境名なら、実運用の手順そのものが `-e coreink-release` になる。→ 不採用。
- 代替: 書き込み後の確認だけに頼る (起動ログの版を見る)。書き込んだあとでは遅い。→ 不採用。

### 2. 判定は `scripts/fw_version.py` で行う
既存の `pre:` スクリプトが版を決めた直後に、`custom_require_release` が真なら、版が `^\d+\.\d+\.\d+$` に合うかを判定する。合わなければ、版と受け付ける形をメッセージに出して、ビルドを中断する (`env.Exit(1)`)。`pre:` スクリプトはビルドの前に走るので、`-t upload` の書き込みにも進まない。
- 判定の関数は、PlatformIO の外からも呼べるようにし、手元で版の値ごとに確認できるようにする (PR #12 の `describe` と同じ作り)。
- `-rc1` などの接尾辞付きのタグ (`0.2.0-rc1`) も受け付けない。実運用に出すのは、確定した版だけにするため。

### 3. 配布用バイナリは CI で作らない・Release に添付しない
ファームウェアには `secrets.h` の中身が埋め込まれる。リポジトリは公開で、Release に添付したバイナリは誰でも取れるため、URL と API キーが公開される。そもそも CI は `secrets.h` を持たず、実機で動く本物のバイナリも作れない。書き込みは、手元の `secrets.h` を持つパソコンから行う。
- 代替: 秘密を実行時に別の場所 (書き込み後の設定など) から読む作りにして、バイナリを秘密なしにする。ファームウェアの構成が大きく変わるので、この change では扱わない。

### 4. CI は変えない
CI は `coreink` と `native` をビルド・テストするだけにする。CI の checkout にはタグがなく (shallow)、`coreink-release` は通らないのが正しい動きで、CI に入れても意味がない。

## Risks / Trade-offs

- [`coreink-release` で通っても、`secrets.h` の中身が間違っていれば動かない] → 版は秘密を保証しない。書き込み後に、実機で1回送信して確認する (既存の手順)。
- [`coreink` を実運用に使われてしまう] → ガードは `coreink-release` を使ったときだけ働く。ドキュメントで「実運用は `coreink-release`」と明記し、起動ログの版 (`-dirty` など) で後から気づけるようにする。
- [タグを打つ前にビルドして `-N-g…` の版になり、失敗する] → 失敗のメッセージで版を示す。順序は「タグ → ビルド → 書き込み」。

## Migration Plan

- 既存の `coreink` の手順は変わらない。実運用の書き込みだけ `-e coreink-release` に切り替える。
- ロールバックは、`[env:coreink-release]` を削除すれば元に戻る。
- PR #12 のマージ後に、この change を実装する。
