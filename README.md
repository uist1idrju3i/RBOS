# RBOS

[![Ask DeepWiki](https://deepwiki.com/badge.svg)](https://deepwiki.com/uist1idrju3i/RBOS)

## 概要

RBOS は Ruby のバイトコードを実行する組み込み OS を目指すプロジェクトです。
mruby/c の VM と rrt0 task scheduler を中核に、Nordic nRF54L15-DK 上で動く構成を検討しています。

## 現状

[firmware/](firmware/) に mruby/c・BM HAL・BLE の初期実装があります。P0 の build・実機確認に加え、P1 は利用者の DK log で自己検査、OOM、BLE 接続中の5分 stress、再接続と広告停止を確認しました。
**P1 は承認済み closeout 条件に対して完了です。** quantum 1 tick の新既定 image `ef8514585aa2` で、公平性を含む自己検査10項目と完全接続400.140059秒の stress が PASS しました。[最終実機証拠と判定の範囲](research/implementation/retrospective-P1.md#新既定-image-の最終-dk-確認と-p1-完了判定)と [checklist](research/implementation/checklist.md#p1-vm-と時間)に記録しています。
P2 の GPIO/Button、`Temperature.read`、内部三電源の `ADC.internal` は実装済みです。[PR #71](https://github.com/uist1idrju3i/RBOS/pull/71) の debug image で P1/P2 の自己検査、SW0〜SW3 の押下・解放、温度と三電源の数値表示を確認しました。外部 ADC は DK の P1.12 のみ対応し、`ADC.new(44)`、`ADC.new("P1.12")`、`ADC.new(:adc_ext0)` のいずれかで指定します。外部 ADC の実機動作、温度・電圧の精度、BLE 接続中の負荷、release 実機は未確認です。[ADC の契約](research/implementation/adc-api.md)と [実装・検証状況](research/implementation/status.md)を参照してください。

DK の LED3（P1.14）1本を [PWM](research/implementation/pwm-api.md) で制御できます。PWM 使用中は同じ pin を GPIO として使えません。実機の波形は未確認です。

[UART](research/implementation/uart-api.md) は `CONFIG_RBOS_UART=y` のときだけ DK の P0.00/P0.01 を使います。ループバックでは Board Configurator で VCOM0 を切り離してください。実機の送受信は未確認です。

[製品設定の保存](research/implementation/storage-api.md)は `CONFIG_RBOS_STORAGE=y` のときだけ有効です。最大8件の値を専用の RRAM 領域に保存できます。

[`RNG.bytes(length)`](research/implementation/rng-api.md) は nRF54L15 の CRACEN を利用して乱数を返します。実機での取得と BLE 併用時の動作は未確認です。

[`Clock.monotonic_ms` と `Clock.monotonic_us`](research/implementation/clock-api.md) で、同じ起動内の経過時間を測れます。実機での精度は未確認です。

[`Power.system_off(wake: :button1)`](research/implementation/system-off-api.md) は、追加設定を有効にした DK で組み込み coordinator から呼び出せます。ボタンで復帰すると新規起動します。実機は未確認です。

GPIO の既定の DeviceTree 許可リストには DK の LED と Button が含まれます（LED0 は C 専用）。外部ヘッダの pin は、回路と資源の競合を確認してから [DeviceTree の許可リスト](research/implementation/gpio-button-api.md)にノードラベル付きの有効な子ノード（`status` は省略または `okay`）として追加できます。

割込みを許可した外部入力には [`GPIO#irq`](research/implementation/gpio-button-api.md#外部-gpio-の割込み) を使えます。CI の追加設定は DK の P1.11 を登録します。実機は未確認です。

[`NFC.start` / `NFC.stop`](research/implementation/nfc-api.md) は、追加設定を有効にした DK を読み取り専用の NFC Type 2 タグとして使います。URI またはテキストを1件設定できます。実機は未確認です。

## 目標/特徴

- mruby/c の task 機能を使った Ruby プログラムのマルチタスク実行。
- C の native class を介した周辺機器へのアクセス。
- 管理処理は C supervisor が担当し、Ruby task は user のみ。Ruby task 同士の隔離は未実装。
- NCS Bare Metal、MCUboot、BLE MCUmgr による **single-bank DFU**。
- mruby 4.0.0 の mrbc で生成した const bytecode の firmware 結合と RRAM からの実行。
- OpenBlink 対応は将来計画。初期の bytecode 更新は firmware DFU のみ。

firmware A/B と bytecode A/B は採用しません。
根拠と制約は [判断記録](research/architecture/decisions.md)を参照してください。

## 対象ハードウェア

対象は Nordic Semiconductor **nRF54L15-DK** です。
firmware の build target は `bm_nrf54l15dk/nrf54l15/cpuapp/s115_softdevice/mcuboot` です。
central は使わないため SoftDevice は **S115 に固定**します。
工事設計認証番号 `220-JP8930` は総務省の DB で nRF54L15 DK の1件と照合しました（2026-11-08）。[照合結果と確認範囲](research/hardware/nrf54l15-dk.md)を参照してください。RBOS 全体の認証や任意の無線設定の適法性を保証するものではありません。
出典、GPIO、書き込み上の注意は [ボード調査](research/hardware/nrf54l15-dk.md)にまとめています。

## アーキテクチャ概要

MCUboot が main application または独立した BLE firmware loader を起動する構成です。
main application は Bare Metal 上の mruby/c VM、HAL、native class と Ruby task から成ります。
slot1 は firmware loader 用で、旧 main application を保持する A/B slot ではありません。
メモリマップと根拠は [構成概要](research/architecture/overview.md)を参照してください。

## リポジトリ構成

| 場所 | 内容 |
|---|---|
| `research/` | 実装準備の調査・判断・未確認事項 |
| `tools/mrubyc-wasm/` | host mrbc と emscripten HAL の共通検査スクリプト |
| `tests/mruby/` | task・Mutex・例外の Ruby smoke test |
| `sig/` | Ruby API の RBS。例外・待機の契約は各 API 文書を参照 |
| `vendor/` | shallow submodule で固定した外部資材 |
| `.agents/skills/` | 開発支援スキル |
| `.github/`、`tests/check-skills/` | skill の一覧とリンクを検査する CI・テスト |

submodule の URL は [.gitmodules](.gitmodules) に記録しています。

| submodule | 上流 | 主なライセンス |
|---|---|---|
| `vendor/mrubyc` | [mrubyc/mrubyc](https://github.com/mrubyc/mrubyc) | BSD-3-Clause |
| `vendor/sdk-nrf-bm` | [nrfconnect/sdk-nrf-bm](https://github.com/nrfconnect/sdk-nrf-bm) | LicenseRef-Nordic-5-Clause |
| `vendor/mruby` | [mruby/mruby](https://github.com/mruby/mruby)（4.0.0、host mrbc） | MIT |
| `vendor/yomiyasu` | [nanaism/yomiyasu](https://github.com/nanaism/yomiyasu) | MIT |

MCUboot は独立 vendor ではなく、sdk-nrf-bm の west manifest が import する NCS の依存として取得します。

版とライセンスの根拠は [調査索引](research/README.md)と [ライセンス調査](research/licenses.md)を参照してください。

## 取得方法

```sh
git clone --recurse-submodules --shallow-submodules https://github.com/uist1idrju3i/RBOS.git
cd RBOS
```

取得済みの checkout で submodule を初期化する場合:

```sh
git submodule update --init --depth 1
```

firmware の build は [BM build 手順](research/implementation/bm-build.md)、DK への書き込みは [DK の準備](research/implementation/dk-provisioning.md)を参照してください。

## ドキュメント

- [公開サイト](https://uist1idrju3i.github.io/RBOS/)（Pages 有効化後に利用可能）。公開用ファイルは [docs/](docs/) にあります。Settings → Pages で Deploy from a branch、main /docs を指定します。

- [調査索引・固定版・判断履歴](research/README.md)
- [段階的な移植計画](research/implementation/porting-plan.md)
- [実装・検証状況](research/implementation/status.md)
- [受け入れチェックリスト](research/implementation/checklist.md)
- [開発ルール](AGENTS.md)

## 開発への参加

まず [AGENTS.md](AGENTS.md) を確認してください。
文書、Issue、PR、コミットは日本語、識別子とソースコード中のコメントは英語で記述します。
main に直接 push せず、作業ブランチから PR を作ります。vendor のファイルは直接編集しません。
仕様の提案では、根拠となる固定版、確認した範囲、未検証の事項を併記してください。

## 開発 / CI

mruby/c が scheduler を担い、製品開発者は Ruby を主に書いて RBOS を使えることを目指します。通常は C の編集を不要にし、DeviceTree などで board を設定する方針です。API を追加する RBOS 開発者は [Ruby API 追加手順](.agents/skills/ruby-api-binding/SKILL.md)を参照してください。

製品 Ruby の書き方は [ruby-idiomatic](.agents/skills/ruby-idiomatic/SKILL.md)、周辺機器 API の契約は [io-api-guideline](.agents/skills/io-api-guideline/SKILL.md)、版と公開準備は [semver](.agents/skills/semver/SKILL.md)にまとめています。利用者向けの変更は [CHANGELOG](CHANGELOG.md)に記録します。

`mruby-wasm` CI は mruby 4.0.0 の mrbc で smoke scripts と将来の `src/**/*.rb` を compile し、smoke scripts を mruby/c の emscripten HAL で実行します。未捕捉例外の検出も検査します。
emsdk 7.0.0 の環境を読み込めば、ローカルでも `tools/mrubyc-wasm/check.sh` を実行できます。必要なツール・試験範囲は [検査手順](tools/mrubyc-wasm/README.md)を参照してください。
Nordic の実機動作を検証する CI ではありません。

## ライセンス

RBOS は [BSD-3-Clause](LICENSE) です。
外部資材にはそれぞれのライセンスが適用され、RBOS のライセンスで一括して再許諾するものではありません。
Nordic 向け利用条件、著作権表示、第三者コードの扱いは [ライセンス調査](research/licenses.md)と各資材の原文を確認してください。
