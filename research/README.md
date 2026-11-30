# 実装前調査

[プロジェクトの README](../README.md)

## 目的と読み方

RBOS の実装に必要な仕様、参照実装、制約、試験項目をまとめます。P0 の記録に続き、P1 の mruby/c 結合・BM HAL・BLE の実装と debug/release build、Wasm の自己検査まで進めました。利用者による P1 CI debug image の DK 自己検査・BLE 接続中の区間統計も記録しています。release の実機起動や高負荷時の資源上限は未確認です。調査日と利用者による方式決定日は 2026-11-08 です。

- **確認済み（資料）**: 固定したソースまたは公式文書から読み取れた内容です。動作確認を意味しません。
- **設計案**: RBOS でこれから実装・評価する方針です。上流が保証する仕様とは区別します。
- **未確認**: 本リポジトリでは試していない内容、外部資料との照合が済んでいない内容です。
- `vendor/...:開始行-終了行` は、この調査で固定した submodule 内の出典です。OpenBlink は固定 SHA の公開リンクを使います。

SDK の build は [BM の再現手順と P1 map 比較](implementation/bm-build.md)に記録しました。P0 の実機操作は[利用者報告](implementation/dk-provisioning.md)と区別し、P1 の未確認項目は [P1 の振り返り](implementation/retrospective-P1.md)にまとめています。host の Wasm build と短い Ruby の実行結果は [mruby/c 能力確認](mrubyc/capability-probes.md)へ分離しました。文書の検査結果を実機試験の代わりに扱わないでください。

P4 の [host/build 受け入れ記録（A1）](implementation/p4-host-acceptance.md)に、PR #45〜#50 の試験、四 profile の CI layout 結果、空・製品 Button の Wasm RAM 内訳をまとめました。実機 pointer、high-water、OOM 後の復旧、DFU、FLASH segment の RWE は Phase B に残しています。

A5 の [toolchain container 評価](implementation/toolchain-container.md)に、公式 image と bundle の四構成比較、hash、CI 移行の理由、BM release に合わせる LTS 方針を記録しました。

## Ruby らしさと共通 I/O API

P2 の [調査判断・検証結果と振り返り](implementation/retrospective-P2.md)に、採用・不採用の理由、四構成の証拠、改善4項目と文書への反映確認をまとめました。P2 のコード実装と CLI 検査は実施済みですが、実機受け入れは未完了です。

実装済みの RBOS 拡張: [ダイ温度 API の契約・検査・未確認条件](implementation/temperature-api.md)。MPIG 六 class の実装完了や P2 全体の完了を意味しません。

ADC: [内部三電源と DK の P1.12・協調待機・busy・DMA 寿命と検査の境界](implementation/adc-api.md)。

GPIO/Button: [物理 pin・mode・foreground 配送・寿命と検査の境界](implementation/gpio-button-api.md)。

現行の [実装・検証状況](implementation/status.md)では、各項目のコード、host/Wasm、BM build、DK の証拠を分けています。

P2 の残る [実機受け入れ手順と log 検査](implementation/p2-acceptance.md)。flash 承認、事前の許容区間、Button、反復測定、SD RAM/queue と5分 stress の証拠を分けて確認します。

[PWM の使い方と対応範囲](implementation/pwm-api.md)に、LED3 の制御と GPIO との排他を記載しました。
[UART の使い方と対応範囲](implementation/uart-api.md)に、UARTE30 の pin と DK のループバック手順を記載しました。

[製品設定の保存](implementation/storage-api.md)に、Ruby API、RRAM の配置、DFU 後の保持条件を記載しました。
[乱数取得](implementation/rng-api.md)に、Ruby API と CRACEN を利用する条件を記載しました。
[単調時刻](implementation/clock-api.md)に、時計の分解能と既存の task 待機との使い分けを記載しました。

[System OFF](implementation/system-off-api.md)に、Button 1 による復帰と停止を拒否する条件を記載しました。

[NFC Type 2 タグ](implementation/nfc-api.md)に、Ruby API、アンテナの予約、設定とライセンスを記載しました。
[BLE 広告と GATT](implementation/ble-api.md)に、Ruby API、通知の上限と MCUmgr との共存条件を記載しました。
[I2C](implementation/i2c-api.md)に、TWIM21 と overlay によるピン指定、Ruby の転送操作を記載しました。
[SPI](implementation/spi-api.md)に、SPIM22、overlay によるピン指定、GPIO による CS と全二重転送を記載しました。

P2 の [開発・証拠検査](implementation/development-gates.md)では、BM preflight、[API 契約・試験在庫](implementation/api-contracts.json)、四構成の成果物 verifier、期限付きの条件待機と四段階の完了状態を定めています。

後続の `ruby-idiomatic` / `io-api-guideline` skill に先立つ調査です。skill 本体・RuboCop・六 class の実装は今回追加していません。

- Ruby: [原則と一次資料](ruby-style/principles.md)、[guide と VM の対応](ruby-style/idiom-compatibility.md)、[組込み idiom](ruby-style/embedded-idioms.md)、[外部の主張の照合](ruby-style/attachment-review.md)。
- 実行の証拠: [版・結果・hash](ruby-style/capability-probes.md)、[成功入力](ruby-style/probe-inputs.md)、[非対応入力](ruby-style/negative-probe-inputs.md)。
- I/O: [固定版と読み方](io-api/overview.md)、[GPIO・ADC・PWM](io-api/gpio-adc-pwm.md)、[UART・I2C・SPI](io-api/serial-buses.md)、[RBS](io-api/rbs-comparison.md)。
- 移植: [community 比較](io-api/community-comparison.md)、[nRF54L15 対応](io-api/nrf54l15-mapping.md)、[rrt0 待機案](io-api/rrt0-integration.md)。pin の承認済み方針は [設計判断](architecture/decisions.md)、出典の条件は [ライセンス](licenses.md)。

## 資料の版

以下の SHA は調査時の `git submodule status` と `.gitmodules:1-16` に基づきます。依存を更新したら、版と引用行も更新します。

| 資料 | 固定した版・commit | 用途 |
|---|---|---|
| RBOS 調査開始点 | `e20433c5c9793f71e9d5548d5b093d395eee7d8a` | README・開発規約の基準 |
| mruby/c | `434bccd609f2a3e90d6bb95c458621898bc6a508` | VM・スケジューラ・C API |
| nRF Connect SDK Bare Metal | v2.0.1 / `51484143c09199e19bccc16fa3b437f7a502a72b` | 公式の開発・DFU 基盤 |
| mruby | 4.0.0 / `831da26b9021de0369d17b71b5667e2941a1a32d` | host mrbc、RITE0400 |
| MCUboot（west 経由） | `fce4dac2e6295cf98bd02a85f7c4254f6102106d` | NCS v3.3.0 の ncs-v3.3.0、ブート処理と署名 |
| yomiyasu | `29d67ccb05e370b5958d72920a9cd1aa829dee80` | 日本語推敲 |
| OpenBlink demo-nrf（主参照） | [`6d22b676d2cf4bc599a7709ecebaa1b890af9e3a`](https://github.com/OpenBlink/openblink-demo-nrf/tree/6d22b676d2cf4bc599a7709ecebaa1b890af9e3a) | nRF54L15、native API、停止経路 |
| OpenBlink MDBT（補助） | [`d6efc07877ebac6bd55519b8458be4629bef80c3`](https://github.com/OpenBlink/openblink-demo-mdbt50q-db-40/tree/d6efc07877ebac6bd55519b8458be4629bef80c3) | Ruby と C の接続例 |

公式サイトの [latest](https://nrfconnectdocs.nordicsemi.com/ncs-bm/latest/nrf-bm/index.html) は可変です。2026-11-08 の調査記録では v2.0.99、sdk-nrf-bm main `14b3836` 由来でした。[single-bank DFU の章](https://nrfconnectdocs.nordicsemi.com/ncs-bm/latest/nrf-bm/app_dev/dfu/single_bank_dfu.html)の方式は固定版 v2.0.1 と同じく single-bank です。再現の基準は latest ではなく上表の固定版とします。固定版の明記は `vendor/sdk-nrf-bm/doc/nrf-bm/app_dev/dfu/single_bank_dfu.rst:6-24` を参照してください。

P2 の [資源予約と配送 context](implementation/resource-reservations.md)には、S115 の DPPI/PPIB 保護、GRTC/IRQ 検査、SD RAM と BM scheduler の診断・未確認項目をまとめています。

[A7 fixture](implementation/a7-fixtures.md)は、配線不要の OUT→PORT/SENSE と ring 飽和、storage0 sentinel の DFU 前後比較の手順です。製品 IN・bonding/settings の保持とは区別します。

## 決定事項

[BM/toolchain の更新監視](implementation/vendor-watch-toolchain.md)には、公開 index と GHCR の対応、通知と重複抑止、監視対象外を記録しています。

| 日付 | 決定 | 文書 |
|---|---|---|
| 2026-11-08 | mruby/c を OS の中核とし、rrt0 で Ruby タスクを多重化 | [タスク](mrubyc/task-scheduler.md) |
| 2026-11-08 | nRF54L15-DK と NCS Bare Metal を使用 | [ハードウェア](hardware/nrf54l15-dk.md) |
| 2026-11-08 | 公式 single-bank DFU、MCUboot + BLE MCUmgr firmware loader | [DFU](dfu/single-bank-dfu.md) |
| 2026-11-08 | `.mrb` は const 配列で firmware に結合し RRAM から実行。旧 storage 方針を置換 | [バイトコード](dfu/embedded-bytecode.md) |
| 2026-11-08 | ファームウェア A/B とバイトコード A/B は検討して不採用 | [判断の記録](architecture/decisions.md) |
| 2026-11-08 | central 不使用、S115 固定。OpenBlink 対応は将来 | [判断の記録](architecture/decisions.md) |

方式決定の根拠は利用者の指示です。この表は 2026-11-08 JST 時点の記録です。権限の扱いは後述の2026-11-15 A2 判断で C/user-only を選び、実装の詳細と受け入れを残しています。emscripten HAL の Ruby 検査 CI は後続作業で実装しました。[検査手順](../tools/mrubyc-wasm/README.md)を参照してください。

## 文書一覧

### 2026-11-15 のセッション再確認

- A2/P3: [C/user-only の設計と Wasm 試作](implementation/a2-p3-design.md)、[Ver 1 と将来転送の脅威モデル・認証候補](implementation/a2-p3-authentication.md)、[特権操作の棚卸し](implementation/a2-p3-privileged-inventory.md)、[HMAC wrapper・PSA/CRACEN/KMU 評価](openblink/hmac-evaluation.md)、[source・実行証拠](implementation/a2-p3-evidence/README.md)。C supervisor と user のみの Ruby 構成は実装済みです。将来の bytecode 転送認証と task 間の隔離は未実装です。
- ZMS: [直接参照の根拠・訂正・未確認条件](dfu/zms-direct-execution.md)、[原報告の履歴](dfu/zms-session-original.md)。既存の保存方式の決定は変えていません。
- mruby/c: [minify・圧縮・圧縮メモリと再測定](mrubyc/bytecode-compression.md)、[入力・生成物 hash と測定データ](mrubyc/bytecode-size-results.json)。
- Wasm toolchain: [emsdk 7.0.0 の更新評価・変更履歴の採否・回帰比較](mrubyc/emsdk-7-update.md)。
- Dependabot A6: [SDK・mruby/c・mruby の個別評価と採否の提案](implementation/a6-vendor-evaluation.md)。全 commit 一覧、製品10入力の比較、Wasm/BM の成功・失敗を記録し、依存の固定値は維持しています。
- 実装計画: [P0〜P6 の照合、未承認の Phase A/B と image 受け渡し](implementation/session-plan-review.md)、[初版](implementation/session-plan-initial.md)、[改訂版](implementation/session-plan-revised.md)、[会話・shell 証拠の抽出](implementation/session-evidence.json)。

### 主題別の文書

| 分野 | 文書 |
|---|---|
| 全体設計 | [構成・起動・メモリ](architecture/overview.md)、[採否と未決事項](architecture/decisions.md) |
| ボード | [nRF54L15-DK](hardware/nrf54l15-dk.md) |
| mruby/c | [版とビルド](mrubyc/overview-and-build.md)、[タスク](mrubyc/task-scheduler.md)、[HAL 移植](mrubyc/hal-porting.md)、[C API](mrubyc/c-api.md)、[設定とメモリ](mrubyc/configuration-and-memory.md) |
| mruby/c の Ruby 能力 | [Ruby-first の能力と制約](mrubyc/ruby-first-capabilities.md)、[Object 等](mrubyc/methods-objects.md)、[container](mrubyc/methods-collections.md)、[数値・文字列](mrubyc/methods-numeric-text.md)、[Task 等](mrubyc/methods-tasks.md)、[opcode](mrubyc/opcode-compatibility.md)、[Wasm 能力確認](mrubyc/capability-probes.md) |
| mruby/c の native 契約 | [値と class API](mrubyc/c-api-values.md)、[container API](mrubyc/c-api-collections.md)、[runtime API](mrubyc/c-api-runtime.md)、[所有権と binding](mrubyc/c-api-ownership.md)、[macro](mrubyc/compile-macros.md)、[メモリ予算](mrubyc/memory-and-sizing.md)、[task lifecycle](mrubyc/scheduler-lifecycle.md) |
| mruby/c の上流資料 | [test/sample/HAL/build](mrubyc/tests-and-samples.md)、[公式 Wiki との照合](mrubyc/official-document-comparison.md) |
| OpenBlink | [構成と再ロード](openblink/architecture.md)、[API と権限](openblink/api-binding-patterns.md)、[HMAC](openblink/hmac-authentication.md)、[将来対応と保存](openblink/future-support.md) |
| NCS Bare Metal | [開発環境](nrf-bm/setup-and-build.md)、[全 component・API・Kconfig 索引](nrf-bm/component-catalog.md)、[SoftDevice と割り込み](nrf-bm/softdevice-and-interrupts.md)、[ライブラリ案内](nrf-bm/libraries.md)、[samples](nrf-bm/samples.md)、[公式 latest 比較](nrf-bm/version-comparison.md) |
| 更新と保存 | [single-bank DFU](dfu/single-bank-dfu.md)、[MCUboot](dfu/mcuboot.md)、[埋め込みバイトコード](dfu/embedded-bytecode.md) |
| 実装準備 | [段階的計画](implementation/porting-plan.md)、[着手前チェックリスト](implementation/checklist.md)、[BM build 再現手順・P1 map](implementation/bm-build.md)、[DK の準備](implementation/dk-provisioning.md)、[署名鍵の手順](implementation/signing-keys.md)、[P0 の振り返り](implementation/retrospective-P0.md)、[P1 の振り返り](implementation/retrospective-P1.md) |
| 配布条件 | [ライセンス](licenses.md) |
| 版と公開 | [SemVer・VERSION・image の制約と承認判断](release/versioning.md) |

先に全体設計と判断の記録を読み、次に担当する分野へ進んでください。各文書末尾からこの索引へ戻れます。
