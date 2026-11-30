# nRF54L15-DK の機能と RBOS の対応範囲

[調査索引](../README.md) / [DK の配線](nrf54l15-dk.md) / [実装・検証状況](../implementation/status.md)

**nRF54L15-DK の全機能を実装したわけではありません。** 対象は nRF54L15 の CPUAPP と S115 を使う RBOS です。「実装済み」は既定構成で利用できる範囲、「opt-in」は追加設定が必要な範囲を示します。どちらも実機での受け入れを意味しません。

Nordic の [SoC インスタンス表](https://docs.nordicsemi.com/r/bundle/ps_nrf54l15/page/chapters/memory.html-topic) と [DK のハードウェア仕様](https://docs.nordicsemi.com/r/bundle/ug_nrf54l15_dk/page/ug/nrf54l15_dk/intro/intro.html) を、[固定版 SDK](../implementation/bm-build.md) の `nrf54l15.dtsi`、`nrf54l_05_10_15.dtsi`、BM ボード定義、RBOS の Ruby API と照合しました。SoC にある機能が、すべて DK のヘッダに出ているわけではありません。また、SDK の DTS にノードがあることと、RBOS がその機能を公開することは別です。

## 利用できる機能

| 機能 | 状態 | 利用できる範囲 |
|---|---|---|
| GPIO、Button、LED、GPIO IRQ | 実装済み | DK の LED1〜3、Button 0〜3。LED0 は C 専用。外部 GPIO と割込み入力は DT で許可する。GPIOTE20/30 を使用 |
| SAADC、TEMP | 実装済み | 内部 DVDD・AVDD・VDD と P1.12（AIN5）。温度は S115 の `sd_temp_get` 経由 |
| PWM | 実装済み | PWM20 channel 0、LED3（P1.14）の1出力。GPIO と排他 |
| UART、I2C、SPI | opt-in | UARTE30 の TX/RX、TWIM21 の 7-bit・100/400 kHz・repeated START、SPIM22 の mode 0〜3・全二重・GPIO CS。I2C/SPI の信号ピンは利用者の overlay で指定 |
| 製品設定の保存 | opt-in | 内蔵 RRAM の専用領域に ZMS で保存。DK の外部 flash や Ruby bytecode の保存とは別 |
| RNG、Clock | 実装済み | PSA/CRACEN で乱数を取得。GRTC から同一起動内の単調時刻を読む |
| System OFF | opt-in | 組み込み coordinator から停止し、Button 1 で復帰 |
| NFC | opt-in | NFCT と TIMER24 を使う読み取り専用 Type 2 タグ。URI またはテキストを1件公開 |
| WDT、BLE、DFU | 実装済み | C が WDT30 を管理。S115 peripheral、app の SMP OS reset、署名付き single-bank loader。Ruby からの BLE 広告変更と GATT read/notify は `ble.conf` で opt-in |

設定、API 契約、host と BM の検査、DK の証拠は [実装・検証状況](../implementation/status.md) から参照できます。

## 未実装の機能と、着手に必要な判断

次の区分は棚卸し時点の整理で、実装順や採用を決めるものではありません。

| 区分 | 機能 | 理由 |
|---|---|---|
| 判断待ち | 汎用 Timer、暦時計、GRTC alarm、タイマーによる System OFF 復帰 | S115・MPSL・BM の予約を除いた資源と、時刻保持・復帰時の API を決める必要がある |
| 判断待ち | KMU/CRACEN の鍵管理・暗号 API、TrustZone を使った Ruby task の隔離 | 起動時の鍵準備と RNG は既存経路で使う。新しい鍵の所有者、権限と隔離の境界は未決定 |
| 判断待ち | BLE central・bonding、802.15.4・独自 2.4 GHz、FLPR/SoftPeripherals | 現行の S115 peripheral 構成にはない。採用には無線スタックや別コアと、資源・メモリの分担を決める必要がある |
| 需要待ち | QDEC20/21、COMP/LPCOMP、I2S20、PDM20/21 | Ruby から接続する機器や、必要なピン、サンプリング、DMA とバッファの条件が決まっていない |
| 需要待ち | SPIS/TWIS、別の SERIAL インスタンス、UART のフロー制御、PWM 多出力、P1.12 以外の外部 ADC | 現行 API の範囲外。用途ごとにピンと共有インスタンスの競合、所有権、同時利用を設計する必要がある |
| 需要待ち | DK の 64 Mbit 外部 flash、nPM1300 の Ruby 制御、NFC の読み取り専用 Type 2 を超える用途 | 内蔵 RRAM や単線 SPI と同じ機能ではない。配線・電源設定と、必要な API を用途に合わせて決める必要がある |
| 対象外 | S115 が管理する RADIO、AAR/CCM 等、システム保護や起動に使う SPU/MPC・UICR・RRAMC 等の直接操作 | 既存スタックや起動処理の所有資源であり、Ruby に生のレジスタ操作を公開しない。詳細は[資源予約](../implementation/resource-reservations.md)を参照 |
| 対象外 | J-Link/USB デバッガー、VCOM の切替、Board Configurator、電流測定・RF 測定端子 | DK 側の開発・計測設備。RBOS の周辺 API ではない。対象 SoC 側の UART/コンソールは別に扱う |
