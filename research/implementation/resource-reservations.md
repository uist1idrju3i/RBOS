# P2 の資源予約と配送 context

[調査索引](../README.md) / [チェックリスト](checklist.md#p2-native-api-と資源)

## 対象と確認の限界

初回調査基準は RBOS `57dcd09`、BM v2.0.1、S115 10.0.1、NCS v3.3.0 です。以下は固定版の仕様と source を照合した予約表であり、実機での競合・時間上限の確認ではありません。温度・三電源 ADC に加え、[GPIO/Button の具体的な pin・channel・IRQ owner](gpio-button-api.md)を反映しました。

S115 の予約は `vendor/sdk-nrf-bm/components/softdevice/nrf54l/s115/s115_API/include/nrf_sd_def.h:54-77` に従います。S115 10.0.1 が NCS v3.3.0 の Controller/MPSL を内包する根拠は `vendor/sdk-nrf-bm/components/softdevice/nrf54l/s115/doc/s115_10.0.1_release-notes.rst:49-51` です。予約全体は [MPSL Integration Notes（3.3.0）](https://docs.nordicsemi.com/bundle/ncs-3.3.0/page/nrfxlib/mpsl/doc/mpsl.html)と [Controller Integration Notes（3.3.0）](https://docs.nordicsemi.com/bundle/ncs-3.3.0/page/nrfxlib/softdevice_controller/doc/softdevice_controller.html)の nRF54L の一覧を合わせて照合しました。

## peripheral と IRQ

| 資源 | 所有者・予約 | RBOS の制約 |
|---|---|---|
| NVIC priority 0/1 | S115 | application IRQ は2–7。IRQ 番号と priority は別の値 |
| RADIO、TIMER10、GRTC_3 | S115 の zero-latency 転送 | IRQ handler と priority を変更しない。`irq_lock()` で止まると仮定しない |
| TIMER20、ECB00 | MPSL | application の直接操作は禁止。TIMER10/20 は `SD_TIMER1X/2X_INSTANCES_USED=1` |
| AAR00/CCM00、RRAMC | Controller | 暗号処理・NVM を独自に動かさず、SD API/BM storage の経路を使う |
| CLOCK、TEMP | MPSL | raw register・nrfx の直接操作をしない。TEMP の IRQ 番号215は利用許可を意味しない |
| GRTC CC7–11、GRTC_3 IRQ229 | S115、mask `0xF80` | nrfx の許可 channel と交差させない |
| GRTC CC0、GRTC_2 IRQ228、SYSCOUNTER | BM system timer | tick と logging timestamp の基盤。RBOS tick は BM timer を使い、CC0 を追加確保しない |
| SWI00–02 | S115、mask `0x7` | SD event は SWI01 IRQ29、NVIC priority6。独自 handler に置き換えない |
| UARTE20 / SERIAL20 IRQ198 | BM console/logging、既定 NVIC priority5 | TX=P1.04、任意 CTS=P1.07。SPIM/TWIM 等の同じ SERIAL20 instance と共有しない |
| UARTE30 / SERIAL30 IRQ260、NVIC priority7 | `CONFIG_RBOS_UART=y` のときだけ RBOS の [UART](uart-api.md) | TX/RX=P0.00/P0.01。RTS/CTS は使わない。shell と同じ SERIAL30 の TWIM/SPIM は併用しない |
| TWIM21 / SERIAL21 IRQ199、NVIC priority7 | `CONFIG_RBOS_I2C=y` のときだけ RBOS の [I2C](i2c-api.md) | SCL・SDA は overlay。同じ SERIAL21 の別機能とは併用しない |
| SPIM22 / SERIAL22 IRQ200、NVIC priority7 | `CONFIG_RBOS_SPI=y` のときだけ RBOS の [SPI](spi-api.md) | SCK・MOSI・MISO は overlay。CS は GPIO を使い、同じ SERIAL22 の別機能は併用しない |
| NFCT、TIMER24 IRQ206 | `CONFIG_RBOS_NFC=y` のときだけ [NFC](nfc-api.md) | TIMER24 は NFCT の不具合回避に使う。割込みの優先度は5で、汎用 timer として使わない |
| GPIOTE20 IRQ1=219、GPIOTE30 IRQ1=269、各 NVIC priority7 | Button backend が instance を所有 | 通常 image は P1 Button0..2 が20、P0 Button3 が30。watch ごとに IN channel を確保・解放し、PORT/SENSE/DPPI は使わない。[A7 fixture](a7-fixtures.md)限定で sw0 を P1.11 の OUT＋PORT/SENSE に置換し、TIMER21→DPPIC20 の接続を動的確保する |
| GPIO P0/P1/P2 | 既定では LED1〜3、Button 0〜3 を公開 | LED1〜3=42/71/46、Button 0〜3=45/41/40/4。Button 所有中の再設定・書き込みは busy。外部ピンは DT の許可リストで追加する |
| SAADC channel0、IRQ213 / NVIC priority7、4-byte aligned static sample | ADC backend | S115 の上記予約には含まれない。内部 DVDD/AVDD/VDD と外部 P1.12（AIN5）を一つの owner で排他し、後発は busy。P1.12 は GPIO/Button と UARTE21/LPUARTE に開放しない。[停止確認と寿命](adc-api.md) |
| PWM20 channel0、P1.14、静的 DMA word | PWM backend | LED3 を GPIO と排他。PWM IRQ は接続せず、停止確認は foreground で行う。[PWM の使い方](pwm-api.md) |
| LED0=P2.09 | C の状態表示専用 | GPIO と Button には公開しない。現行 board の LED は active-high |

IRQ 接続の根拠は `vendor/sdk-nrf-bm/subsys/softdevice_handler/irq_connect.c:47-74`、SD event は `vendor/sdk-nrf-bm/components/softdevice/nrf54l/s115/s115_API/include/nrf_soc.h:81-85`、BM の予約は `vendor/sdk-nrf-bm/doc/nrf-bm/drivers/allocation_interrupts.rst:9-18,26-38` です。pin は `vendor/sdk-nrf-bm/boards/nordic/bm_nrf54l15dk/include/board-config.h:36-107` に従います。NFC timer は `vendor/sdk-nrf-bm/doc/nrf-bm/libraries/nfc/integration_notes.rst:33-57` が根拠です。board-config の override は各 backend 追加時にも再照合します。

**温度の経路変更（利用者承認）**: 既存計画の TEMP 直接操作は MPSL 予約と衝突するため、2026-11-12 に利用者が S115 公式 API の利用を承認しました。`sd_temp_get` は0.25°C単位、約50 µsの同期 API です。計画をこの経路へ変更し、TEMP register・nrfx_temp・IRQ215の直接利用はしません。[Temperature.read の契約と backend](temperature-api.md)を実装しましたが、同期処理・精度の実機評価は未完了です。根拠: `vendor/sdk-nrf-bm/components/softdevice/nrf54l/s115/s115_API/include/nrf_soc.h:582-591`。

## DPPI と PPI bridge

| instance | S115 mask | 予約 channel |
|---|---|---|
| DPPIC00 | `0x0000000A` | 1、3 |
| DPPIC10 | `0x00000FFF` | 0–11 |
| DPPIC20 | `0x00000001` | 0 |
| PPIB00 / PPIB10 | 各 `0x0000000F` | 各0–3 |
| PPIB11 / PPIB21 | 各 `0x00000001` | 各0 |

上の mask は S115 header を正本とし、C に数値を重複定義しません。nrfx の bridge allocator は00–10と11–21を対で扱うため、両端の予約 mask の OR を渡します。表にない資源を無条件に空きと扱わず、hardware の channel 数、group、bridge 経路と driver の既存利用を採用時に確認します。

従来選ばれていた NCS の `nrfx_reserved_resources_ncs.h` は、`CONFIG_BT_LL_SOFTDEVICE` と `CONFIG_MPSL` が有効な場合に予約を追加します。standalone `CONFIG_SOFTDEVICE_S115` だけではこの経路に入りません。RBOS は `firmware/include/rbos_reserved_resources.h` で S115 の mask を nrfx の予約へ渡し、既存 NCS header を取り込む構成にしました。既存の GRTC/DT 等の制約は残します。これは allocator の保護であり、raw register 操作へのアクセス制御ではありません。

`NRFX_RESERVED_RESOURCES_HEADER` は SDK の非公開 Kconfig symbol なので、`.conf` に代入せず application Kconfig の先行 default で選択します。CMake の include path は app だけでなく Zephyr/nrfx library にも渡します。`resources.c` は最終設定で選ばれた header を使い、DPPI/PPIB の予約漏れ、GRTC の交差、SCHED 以外、HAL の NVIC 前提違反と512 B未満の BM heap を build 時に拒否します。512 Bは既存構成の下限であり、実負荷に十分な容量と証明した値ではありません。

## callback の context と寿命

| 経路 | context・保持するもの | 禁止事項・失敗時 |
|---|---|---|
| S115 zero-latency IRQ | SoftDevice の handler へ転送 | Ruby、RBOS ring、allocation、refcount、task 操作をしない |
| SD event IRQ → BM defer | application IRQ、payloadなしの poll 通知 | `bm_scheduler_defer()` の `-ENOMEM` を容量不足として扱う。SDK は warning を出すが、配送保証にはならない |
| BM process → SDH BLE/SoC observer | foreground、SDH の一時 event buffer | observer 内でも Ruby へ再入しない。非同期に渡す field は所有する buffer へコピーする |
| Button IRQ → RBOS ring | priority7。値と generation だけを固定長16件の ring へコピー | IRQ で Ruby・allocation・refcount・task 操作をしない。pin/generation ごとに coalesce、新着 drop と飽和 counter を使用 |
| SAADC IRQ → 専用 mailbox | priority7、一つの request の校正・完了・STOPPED と sample | Ruby・allocation・refcount・task 操作をせず、foreground が phase を進める。一般 ring の満杯に依存しない |
| system service / HAL idle | Ruby の C callback / foreground、BM process と ADC/Button service を実行 | VM を再入せず、ADC の期限・停止確認、Button の最大16件の mailbox 配送と orphan 回収を処理する。Ruby block は caller task の wait/each_event で実行 |

BM scheduler は `sizeof(struct bm_scheduler_event) + len` を固定 heap から `K_NO_WAIT` で確保し、payload をコピーします。handler 実行が終わるまでその allocation は解放されません。512 Bを512件、あるいは `512 / header` 件の保証として扱いません。`resource_probe.c` は SoftDevice 有効化・VM 作成前に payload 0/16/64 Bを各最大64件まで defer し、drain 後の再確保・内容・件数を確認します。`scheduler_probe payload=… accepted=… delivered=… exhausted=… recovered=…` を出し、64件到達で exhausted=0なら容量は下限だけです。probe の host 検査と実 SDK build は成功しても、実機での件数・SDH producer が同居する時の余裕は未確認です。起動後の queue を意図的に枯渇させる試験は行いません。`bm_scheduler_process()` は空になるまで drain するため、厳密な時間上限は P6 に残します。出典: `vendor/sdk-nrf-bm/lib/bm_scheduler/bm_scheduler.c:22-80`。

console は利用者承認の UARTE20 を維持します。[資源のビルド時検査](../../firmware/src/resources.c)では、BM UARTE を必須とし、shell と NFC Type 4 Tag ライブラリを禁止します。`CONFIG_RBOS_NFC` と NFC Type 2 Tag ライブラリ（`CONFIG_NFC_T2T_NRFXLIB`）は両方有効か、両方無効でなければなりません。UART を有効にした build でも、UARTE30 は取得時だけ初期化します。pairing/bonding は現行どおり拒否するため、P2 では peer partition や BM_ZMS/SD storage の予算を追加しません。将来採用する際に改めて予約します。

## SD RAM と build の証拠

BLE 有効化後に `nrf_sdh_ble_sd_ram_usage_get()` の値を記録します。SDK の `CONFIG_NRF_SDH_BLE_LOG_SD_RAM_USAGE=y` も有効にし、SD RAM の始点・終点・使用 byte と、app RAM 開始位置を下げられる場合の案内を出します。起動診断は次の field です。

```text
resources sched_bytes=<heap設定byte> sched_header=<event headerのsizeof> service_ms=<周期> sd_ram=<BLE有効化後のbyte>
```

SD RAM の最小値 `0x1080` は現在の BLE 設定での実使用量ではありません。SDK は `sd_ble_enable()` に最終 app RAM 開始位置を渡して必要量を得ます。失敗時は既存の BLE 初期化失敗として停止し、診断は成功後だけ出します。予約 SRAM の境界を静的 map の app 使用 RAM や mruby/c pool と混同しません。出典: `vendor/sdk-nrf-bm/subsys/softdevice_handler/nrf_sdh_ble.c:247-286`。

`collect-evidence.sh` は従来の `.config` / map に生成 `zephyr.dts` と全 image 別の `resource-configurations.json` を加えます。JSON は関連する有効設定の抜粋であり、未掲載の symbol が無効という判定には使いません。全設定は `.config` を参照します。PEM と `keyfile.json` を除外する規約は維持します。

host の `test_resources.py` は SDK の代役 header を使う compile 検査です。正常、予約 mask の追随、五つの allocator の予約漏れ、dispatch/heap/IRQ 設定の破壊、GRTC 衝突を検査します。実際の SDK header との結合は firmware の四構成 build で確認し、どちらも DK での IRQ・SD RAM・queue 容量試験の代わりにはしません。

[調査索引へ戻る](../README.md)
