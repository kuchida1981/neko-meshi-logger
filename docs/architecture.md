# コードの構造（図）

実装を読むための図。ファームウェア（`src/`、`lib/`）の構造と動きを、コードに沿って書く。

- 「何を作るか」「画面やブザーの決まり」は [設計](design.md) が原本。この文書は、それがコードのどこでどう動くかの案内にとどめる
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
    M->>M: 確定音を鳴らす（短く高い1回。鳴り終わりは待たず、描画とWi-Fiへ進む）
  end

  opt 描画が必要（Ignore以外）
    M->>D: 1回目の描画（未送信の印は、押す前からの分だけ）
  end

  opt Record（送信する）
    M->>C: Wi-Fiにつなぐ（NTPですでにつないでいれば使い回す）
    alt つながった
      loop 古い順に最大8件、合計15秒まで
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

  M->>M: 結果のブザーを鳴らす（Recordは、未送信が残るかで1回か3回。確定音の鳴り終わりを待ってから）
  M->>M: Wi-Fiを閉じて電源オフ
```

## 起動時の判定

`feeding::evaluate_boot` が、起動の理由と時計の状態から次の4つのどれかを決める。判定のあと、動作は4つで次のように変わる。

```mermaid
flowchart TD
  start(["起動"]) --> w{"電源ボタンで起きた?"}
  w -- いいえ --> redraw["RedrawOnly<br/>画面を描き直すだけ<br/>音なし、送信なし"]
  w -- はい --> clk{"時計が信用できる?<br/>RTCの電圧が正常で<br/>NTPで合わせた記録がある<br/>または、今回NTPが成功した"}
  clk -- いいえ --> unset["ClockUnset<br/>「時計未設定」を表示<br/>音なし、記録なし、送信なし"]
  clk -- はい --> win{"前回の記録から<br/>5分未満?"}
  win -- はい --> ignore["Ignore<br/>画面は書き換えない<br/>下降音のブザー、送信なし"]
  win -- いいえ --> record["Record<br/>前回を「その前」に送り、今の時刻を記録<br/>描画して送信"]
  record --> sent{"送信後、未送信が残る?"}
  sent -- いいえ --> s1["ブザー1回"]
  sent -- はい --> s3["ブザー3回<br/>画面に「未送信」"]
```

- 画面への描画は `should_draw` で決まる。`Ignore` だけが描かない（電子ペーパーは電源なしで表示を保つため、前回の表示が残る）
- 送るのは `Record` のときだけ（`should_send`）
- 時計が信用できない状態で押されると `ClockUnset` になり、時計を直すまで記録も送信もしない

## 未送信キュー

押すたびに、記録はまずキューに入る。送信できたものだけがキューから消える。キューは NVS に保存され、次の起動でも残る。

```mermaid
stateDiagram-v2
  [*] --> 未送信: 記録したとき、送る前に追加して保存
  未送信 --> 送信済み: 200
  未送信 --> 破棄: 400（直らないので捨てる。ログに残す）
  未送信 --> 未送信: 403、5xx、接続失敗、タイムアウト<br/>その起動の送信を止め、次の起動で再送する
  未送信 --> 破棄: キューが64件を超え、いちばん古くなった
  送信済み --> [*]
  破棄 --> [*]
```

1回の起動での送信は、`flush_queue` が次の流れで進める。

```mermaid
flowchart TD
  a(["Wi-Fiにつながった"]) --> e{"キューが空?"}
  e -- はい --> done(["送信を終える"])
  e -- いいえ --> n{"今回すでに8件試した?"}
  n -- はい --> stop(["途中でやめる<br/>残りは次の起動で送る"])
  n -- いいえ --> t{"合計15秒を使い切った?"}
  t -- はい --> stop
  t -- いいえ --> p["いちばん古い1件をPOST<br/>1件の制限は5秒と残り時間の短いほう"]
  p --> c{"classify_response"}
  c -- "200（kSent）" --> rm["キューから消す"]
  c -- "400（kDrop）" --> rm2["キューから消す<br/>（送れない形のため）"]
  c -- "それ以外（kKeepAndStop）" --> keep(["キューに残して止める"])
  rm --> e
  rm2 --> e
```

数字（8件、15秒、5秒、64件）は `include/config.h` で決める。
