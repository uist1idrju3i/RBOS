# 実装・検証状況

[調査索引](../README.md) / [DK の機能と対応範囲](../hardware/nrf54l15-dk-capabilities.md) / [受け入れチェックリスト](checklist.md)

基準: main `54c504e4ba49fdcaabf2faa3c0c3c0cd1776d988`、firmware `0.2.0+0`（未公開）。このコミットの DK 実機動作は未確認です。

`implementation` はコードの有無、`host_wasm` は host/Wasm の検査、`bm_build` は対象 SDK での build と成果物の検査、`real_hardware` は DK での観測を示します。[各検査の合格範囲](development-gates.md#4-時間と完了条件)を参照してください。実機欄では「旧版で確認」「基本動作のみ」「承認済みの条件で完了」と、証拠のない「未確認」を分けます。「未確認」は失敗を、「対象外」は合格を意味しません。

| 項目 | implementation | host_wasm | bm_build | real_hardware |
|---|---|---|---|---|
| P0: 固定 SDK・署名・初回準備 | 実装済み | 対象外 | debug/release と再現性の[記録](retrospective-P0.md) | 旧版で承認済みの条件を達成。erase なしの初回準備と保持は未確認 |
| P1: VM・tick・公平性・OOM | 実装済み | smoke・Mutex fault | debug/release の[比較](bm-build.md#p1-の-build-結果と-map-比較) | [旧版で承認済み closeout](retrospective-P1.md#新既定-image-の最終-dk-確認と-p1-完了判定)。PR #71 でも P1 自己検査 PASS を観測。現行版の BLE 負荷は未確認 |
| P2: GPIO/Button・固定長 ring | 実装済み。既定の公開範囲は LED1〜3 と Button 0〜3。LED0 は C 専用。外部ヘッダのピンは DT で追加 | [共有契約、IRQ adapter、寿命と overflow](gpio-button-api.md#検査と実機の境界) | PR #71 の debug で IRQ219/269 の vector を照合。外部ヘッダを追加した一般用途の構成は未確認 | 基本動作のみ。PR #71 で P2 native setup と SW0〜SW3 の押下・解放を確認。外部ヘッダ、電位、IRQ latency・競合、飽和と負荷は未確認 |
| P2: ダイ温度・内部三電源 ADC | 実装済み。ADC の待機は `while` と結果式を使い、`ensure` で後処理する | [契約・fake](api-contracts.json)、ADC の停止・回収、mrbc 更新後の診断タスクでの反復測定 | PR #71 の debug で IRQ213 と Float 設定を照合。PR #95 で新しい mrbc を使うビルドとリンクを確認 | 基本動作のみ。PR #71 で 211 sample の数値表示を確認。精度、校正、DMA/停止、BLE 負荷は未確認 |
| 外部 pin ADC | DK の P1.12（AIN5）のみ実装。内部 ADC と SAADC を共有 | [契約・fake](adc-api.md#検査と未確認条件)、pin 選択、相互排他、停止・回収 | preflight が pin、IRQ、UART との競合を検査 | 未確認 |
| PWM | DK の LED3（P1.14）1出力を実装。GPIO と排他 | [契約・fake](pwm-api.md#検査と出典)、設定・停止・再利用 | preflight で DT と PWM20 の所有権を検査 | 波形と BLE 負荷は未確認 |
| UART | DK の UARTE30 を TX/RX のみで実装。既定で無効 | [契約・fake](uart-api.md)、部分転送・timeout・停止・再利用 | 有効時の preflight で pin と SERIAL30 の所有権を検査 | DK のループバックは未確認 |
| 製品 storage | DK の専用 RRAM 領域を ZMS で使用。既定で無効 | [契約・fake](storage-api.md)、非同期処理・入出力・中断 | 有効時の preflight で RRAM 領域の非重複を検査 | 電源断・DFU 後の保持は未確認 |
| RNG | [`RNG.bytes`](rng-api.md) を実装。既存の PSA と CRACEN を利用 | 長さ、バイナリ値、backend の失敗と再試行 | CRACEN の PSA 設定をコンパイル時に検査 | 取得と BLE 併用時の応答時間は未確認 |
| 単調時刻 | [`Clock.monotonic_ms` / `monotonic_us`](clock-api.md) を実装。既存の GRTC を読む | 丸め、32 bit を超える値、引数の拒否 | 64 bit・1 MHz の構成とリンクを検査 | 精度と BLE・低消費電力状態での動作は未確認 |
| P2: 資源予約・SD RAM・scheduler 容量 | [予約と起動診断](resource-reservations.md)を実装 | scheduler probe の host 検査 | preflight と生成設定・map | SD RAM の実測照合、負荷中の SDH 枯渇・回復は未確認 |
| System OFF | [Button 1 による復帰](system-off-api.md)。既定では無効 | 呼出し元と引数、busy、fake の記録を検査 | opt-in で GPIO と停止処理のリンクを検査 | 消費電流、Button wake と reset reason は未確認 |
| GPIO の外部割込み | [DT で登録した入力を購読](gpio-button-api.md#外部-gpio-の割込み)。タスク再起動時に古い購読を解除し、失敗時は再試行する。デバウンスはマイクロ秒で判定する | エッジ選択、デバウンス、通知の破棄、解除、再起動後の再購読と解除失敗からの復帰を検査 | CI debug と preflight に P1.11 の fixture。ビルドとリンクを検査 | 捕捉率、電気特性、デバウンスの実測は未確認 |
| NFC Type 2 タグ | [読み取り専用の URI・テキスト](nfc-api.md)。既定では無効 | NDEF のバイト列、上限、所有権と task 終了を検査 | preflight で T2T ライブラリと NFCT handler を照合 | アンテナ、読み取りと BLE 併用は未確認 |
| P3: C supervisor・user のみの Ruby・LED0 予約 | 実装済み。Task API は従来どおり | maintenance・再入・全 task 終了後と pin 拒否 | [wrapper の link 経路](../../firmware/README.md)を検査 | PR #71 の自己検査は P1/P2 の範囲。常時 ready／全 task 終了後の保守と LED0 の状態遷移は未確認 |
| P3: WDT30・fatal・reset reason | 実装済み | feed・停滞・halt/reboot の[検査](../../firmware/README.md) | 設定、symbol、署名 image との照合 | timeout、reset reason、debugger halt、release fatal は未確認 |
| P3: task 間の隔離・将来の認可 | 未実装。旧 system Ruby role は採用せず、native memory の完全 sandbox は対象外 | A2 の試作は製品の隔離試験ではない | 対象外 | 対象外 |
| P4: const bytecode | 生成、manifest、組込み、配置 gate を実装 | [例外・OOM・RAM 分類](p4-host-acceptance.md) | PR #50 の四 profile で FLASH 内の非 writable section と byte 一致を照合 | pointer/alignment、high-water、OOM 後の復旧は未確認 |
| P5: app BLE 広告・DLE/ATT MTU | `RBOS_XXXX`、無期限 SLOW、再広告、251/247 と相手の要求への応答を実装 | 名前生成の host 検査 | app の[設定照合](../../firmware/README.md) | 現行版の名前・広告・実効値・消費電力は未確認。旧 P1 の停止観測とは別 |
| [Ruby BLE](ble-api.md) | `ble.conf` で opt-in。広告データと GATT read/notify | 広告、購読、通知、SMP 優先を Wasm fake で検査 | BM preflight は `ble.conf` を含む。firmware CI の debug job は含まない | 未確認。scan response、read/notify、再接続、SMP reset・DFU との共存が残る |
| P5: app OS reset・single-bank loader | app は OPEN の reset 専用。loader は `RBOS_DFU`、image は署名を検証。command 認証なし | reset state machine の host 検査 | app/loader 設定と容量を照合 | 旧版の loader 入口のみ[記録](dk-provisioning.md#記録表)。現行 app → loader → 更新後の起動、切断・電源断・不正署名は未確認 |
| P5/P6: 製造・公開 | 正式 tag と production 承認の署名 workflow、開発鍵拒否を実装。製造と復旧の運用は未完了 | release policy の静的検査 | 試験鍵の release build は本番署名と別 | 固有鍵での release 起動・ERASE_NONE、IRoT/installer・BOOTCONF lock は未確認 |
| P6: CI・証拠 | Nordic 公式 container の digest 固定、map/hash・第三者 notice の収集、文書と Wasm 検査を実装 | 静的回帰と Wasm CI | 通常 artifact は7日保存。正式 release の長期保管とは別 | DK の長時間試験や実機の証拠保管は未完了。最終ライセンス適合の判断にも CI は代用不可 |
| P6: 飽和・保持・厳密な上限 | [A7 fixture](a7-fixtures.md)と統計を実装。厳密な上限・個別 task の進行保証は未実装 | fixture の静的検査。実時間は対象外 | fixture を build する経路あり | ring 飽和、保持、長時間負荷、pool/IREP/stack/queue の上限は未確認 |
| [I2C](i2c-api.md) | `i2c.conf` と overlay で opt-in。TWIM21 | バイト列、repeated START、エラー、所有権と取り消し | CI debug と preflight、IRQ199 | 未確認。100/400 kHz、NACK/STOP、再取得、BLE 併用が残る |
| [SPI](spi-api.md) | `spi.conf` と overlay で opt-in。SPIM22 と GPIO CS | 全二重、エラー、所有権と取り消し | CI debug と preflight、IRQ200 | 未確認。mode・周波数、CS と波形、中断後の再取得、BLE 併用が残る |
| 将来の API・保存・転送 | 動的 bytecode 転送・reload・認証は未実装 | 対象外 | 対象外 | 対象外 |

## 基準コミットまでの変更と検査

- [PR #90](https://github.com/uist1idrju3i/RBOS/pull/90)（`c1f03da`）: GPIO IRQ の再購読、解除失敗からの復帰、デバウンスの回帰を Wasm の [GPIO fixture](../../tests/mruby/gpio_irq.rb) で検査しました。CI の BM preflight、4構成のビルド、成果物の検査も合格しました。
- [PR #93](https://github.com/uist1idrju3i/RBOS/pull/93)（`1917edb`）: 日本語文書の推敲ツール `vendor/yomiyasu` を `v3.6.1` に更新しました。
- [PR #94](https://github.com/uist1idrju3i/RBOS/pull/94)（`a8c1119`）: [Wasm CI の emsdk](../../tools/mrubyc-wasm/README.md) を `7.0.5` に更新しました。製品のファームウェアや API は変更していません。
- [PR #95](https://github.com/uist1idrju3i/RBOS/pull/95)（`54c504e`）: ホストの `mrbc` を生成する `vendor/mruby` を `4.1.1`（Prism `1.9.0`）に更新しました。製品 VM は mruby/c `release4.0.0` のままです。タスク終了時に VM のアサーションが起きる構成を避けるため、[`ADC#__measure`](../../src/rbos/adc.rb) ではブロックからの非ローカル `return` を `while` と結果式に置き換えました。ADC の反復測定と後処理を含む Wasm 検査、BM preflight、debug・release・stress・oom のビルドと成果物検査が合格しました。

## 確認済みの実機証拠

以下はすべて旧版の DK での記録です。観測結果は、それぞれのイメージと試験条件に限ります。

- **P0：旧版で承認済みの条件を達成。** [利用者報告](dk-provisioning.md#記録表)に、PCA10156 rev. 1.0.0 での鍵準備、起動、LED0、VCOM コンソール、ボタンからの loader 起動、書き込み後の起動を記録しています。同じ版を転送した BLE upload は、別の版に更新できた証拠ではありません。
- **P1：旧版で承認済みの条件を達成。** [最終記録](retrospective-P1.md#新既定-image-の最終-dk-確認と-p1-完了判定)に、`ef8514585aa2` の自己検査と完全接続 400.140059 秒の負荷試験があります。旧版の [OOM](../../tests/check-changes/oom-capture.txt) と [再接続・広告停止](../../tests/check-changes/stress-reconnect-capture.txt) は現行版の受け入れには使いません。
- **P2：基本動作のみ。** [PR #71](https://github.com/uist1idrju3i/RBOS/pull/71) の debug/SELFTEST `4030ef5675f29cf3efe8ffac25c9991194f21df3` で、P1/P2 自己検査、SW0〜SW3 の押下・解放、温度と三電源の 211 sample の数値表示を確認しました。app signed bin の SHA-256 は `056cda6db36a5a70eef6a9be765b3043034ec59ab2b6ee4f32173d82251a0018`。精度と負荷を含む [P2 の実機受け入れ](p2-acceptance.md)は未完了です。
