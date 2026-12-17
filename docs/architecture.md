# コードの構造（図）

実装を読むための図。ファームウェア（`src/`、`lib/`）の構造と動きを、コードに沿って書く。

- 「何を作るか」は [設計](design.md)、振る舞いと数値（画面、ブザー、再送、件数、時間）は `openspec/specs/` とコード（`include/config.h`）が原本。この文書は、それがコードのどこでどう動くかの案内にとどめ、値や決まりは書き写さない
- 端末から n8n、スプレッドシートまでの全体の流れは [設計の「構成と処理の流れ」](design.md#構成と処理の流れ) を参照
- コードを変えたら、この文書の図も合わせて直す

## モジュール構成

判断だけを行う純粋なロジックを `lib/feeding_logic` に分け、ハードウェアに触る処理を `src/` に置く。`lib/feeding_logic` は Wi-Fi・NVS（保存領域）・時計に触らないので、パソコン上のテスト（`native`）で動かせる。

```mermaid
flowchart TD
  subgraph src["src/（実機のみ。Arduino + M5Unified）"]
    main["main.cpp<br/>起動の流れをまとめる"]
    wake["wake_reason<br/>ボタンで起きたか"]
    clock["clock_sync<br/>RTC、Wi-Fi接続、NTP"]
    storage["storage<br/>NVSの読み書き"]
    display["display_epd<br/>電子ペーパーの描画"]
    buzzer["buzzer<br/>ブザー"]
    webhook["webhook_client<br/>HTTPSでPOST"]
  end

  subgraph lib["lib/feeding_logic/（純粋ロジック。nativeでテスト）"]
    fl["feeding_logic<br/>起動時の判定、NTPが要るか<br/>表示の文字、JST変換"]
    sl["send_logic<br/>未送信キュー、送信の結果の分類<br/>JSON作成、診断情報（diag）の組み立て"]
  end

  cfg["include/config.h<br/>しきい値、タイムアウト、音"]
  sec["include/secrets.h<br/>Wi-Fi、URL、APIキー（git管理外）"]
  ver["include/firmware_version.h<br/>FW_VERSION（ビルド時に scripts/fw_version.py が注入）"]

  main --> wake
  main --> clock
  main --> storage
  main --> display
  main --> buzzer
  main --> webhook
  main --> fl
  main --> sl
  sl --> fl
  display --> fl
  buzzer --> fl
  storage --> sl

  main --> cfg
  clock --> cfg
  clock --> sec
  webhook --> sec
  main --> ver

  t1["test/test_feeding_logic"] -.-> fl
  t2["test/test_feeding_send"] -.-> sl
```

| 置き場所 | 役割 |
| --- | --- |
| `src/main.cpp` | 起動してから電源を切るまでの流れ。`loop()` は使わない（USB給電のときだけ待機する） |
| `lib/feeding_logic` | 「前回から5分以内か」「NTPで合わせるか」「画面に何を出すか」など、状態から結果を決める関数 |
| `lib/feeding_logic`（`send_logic`） | 未送信キューの追加・保存形式、送信結果の扱い、送信JSONの組み立て、診断情報（diag）の組み立てと、最初の1件への付与 |
| `src/clock_sync` | 内蔵時計（RTC）の読み出し、Wi-Fi接続（起動ごとに1回だけ試す）、NTPで時計を合わせる |
| `src/storage` | NVSに、最後の記録・その前の記録・最後にNTPで合わせた時刻・未送信キュー・前回の送信の失敗（`last_err`）を保存する |
| `src/webhook_client` | 証明書を検証して `x-api-key` ヘッダー付きでPOSTする。接続は使い回す |

## 起動から電源オフまで

電源ボタンを押すと端末が起動し、1回の起動のうちに記録・表示・送信・ブザーを済ませて電源を切る。コードは `src/main.cpp` の `setup()` の順に対応している。

```mermaid
sequenceDiagram
  autonumber
  participant M as main.cpp
  participant L as feeding_logic
  participant S as storage（NVS）
  participant C as clock_sync（RTC、Wi-Fi、NTP）
  participant D as display_epd
  participant N as n8n（Webhook）

  M->>M: ボタンで起きたか、電池電圧を調べる
  M->>S: 保存済みの状態と未送信キューを読む
  M->>C: RTCを読む
  M->>L: decide_ntp_sync
  L-->>M: NTPが必要か

  opt 時計が信用できない（kRequired）
    M->>C: sync_time_with_ntp（Wi-Fiにつなぐ）
    C-->>M: 成功か失敗か
  end

  M->>L: evaluate_boot
  L-->>M: Record / Ignore / ClockUnset / RedrawOnly

  opt NTPで合わせられた
    M->>S: 最後にNTPで合わせた時刻を保存
  end

  alt Record（記録する）
    M->>S: 最後の記録とその前の記録を保存
    M->>S: 未送信キューに追加して保存
    Note over M,S: 送信中に電源が落ちても記録が残るよう、送る前に保存する
    M->>M: 確定音を鳴らす（鳴り終わりは待たず、描画とWi-Fiへ進む）
  end

  opt 描画が必要（Ignore以外）
    M->>D: 1回目の描画（未送信の印は、押す前からの分だけ）
  end

  opt Record（送信する）
    M->>C: Wi-Fiにつなぐ（NTPですでにつないでいれば使い回す）
    alt つながった
      loop 古い順に、件数と時間の上限まで（flush_queue）
        M->>N: POST（1件）
        N-->>M: HTTPステータス
      end
      M->>S: 残ったキューを保存
      opt この起動でNTPを使っていない
        M->>C: NTPで時計を合わせる（送信のあと）
        M->>S: 最後にNTPで合わせた時刻を保存
      end
    else つながらない
      Note over M: 送信せず、キューはそのまま残る
    end
    opt 「未送信」の印を変える必要がある
      M->>D: 2回目の描画
    end
  end

  M->>M: 結果のブザーを鳴らす（確定音の鳴り終わりを待ってから。回数は feeding-sound の spec）
  M->>M: Wi-Fiを閉じて電源オフ
```

## 起動時の判定

`feeding::evaluate_boot` が、起動の理由と時計の状態から次の4つのどれかを決める。各結果での画面とブザーの決まりは [設計の表](design.md#画面と失敗時の動き) を参照。

```mermaid
flowchart TD
  start(["起動"]) --> w{"電源ボタンで起きた?"}
  w -- いいえ --> redraw["RedrawOnly"]
  w -- はい --> clk{"時計が信用できる?"}
  clk -- いいえ --> unset["ClockUnset"]
  clk -- はい --> win{"前回の記録から<br/>二度押しの間隔内?"}
  win -- はい --> ignore["Ignore"]
  win -- いいえ --> record["Record<br/>前回を「その前」に送り、今の時刻を記録<br/>描画して送信"]
```

- 時計が信用できるかの判定は [feeding-record](../openspec/specs/feeding-record/spec.md)、[device-clock](../openspec/specs/device-clock/spec.md) の spec を参照
- 画面への描画は `should_draw`、送信は `should_send` で決まる。コード上の分岐はこの2つの関数にある

## 未送信キュー

押すたびに、記録はまずキューに入る。送信できたものだけがキューから消える。キューは NVS に保存され、次の起動でも残る。各状態に移る条件（応答コードごとの扱い、件数の上限）は [feeding-send](../openspec/specs/feeding-send/spec.md) が原本。

```mermaid
stateDiagram-v2
  [*] --> 未送信: 記録したとき、送る前に追加して保存
  未送信 --> 送信済み: kSent
  未送信 --> 破棄: kDrop
  未送信 --> 未送信: kKeepAndStop
  未送信 --> 破棄: キューの上限を超えた
  送信済み --> [*]
  破棄 --> [*]
```

1回の起動での送信は、`flush_queue` が次の流れで進める。

```mermaid
flowchart TD
  a(["Wi-Fiにつながった"]) --> e{"キューが空?"}
  e -- はい --> done(["送信を終える"])
  e -- いいえ --> n{"今回の件数の上限に達した?"}
  n -- はい --> stop(["途中でやめる<br/>残りは次の起動で送る"])
  n -- いいえ --> t{"合計時間を使い切った?"}
  t -- はい --> stop
  t -- いいえ --> p["いちばん古い1件をPOST"]
  p --> c{"classify_response"}
  c -- "kSent" --> rm["キューから消す"]
  c -- "kDrop" --> rm2["キューから消す"]
  c -- "kKeepAndStop" --> keep(["キューに残して止める"])
  rm --> e
  rm2 --> e
```

件数と時間の上限は `include/config.h` で決める。値と応答コードの扱いは [feeding-send](../openspec/specs/feeding-send/spec.md) を参照。
