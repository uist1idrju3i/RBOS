# Button 1 で復帰する System OFF

[調査索引](../README.md) / [実装・検証状況](status.md)

`Power.system_off(wake: :button1)` は MPIG にない RBOS 拡張です。DK の Button 1（SW1、P1.09）だけを受け付けます。wake を省略した場合、別の Symbol、余分な位置引数・キーワードは `ArgumentError`、nil や String など Symbol でない wake は `TypeError` です。

System OFF に入ると BLE を含めてアプリが停止し、復帰にはボタン操作などが必要です。誤操作でリモート管理できなくなるため、`firmware/system-off.conf` を加えたビルドでだけ有効にします。既定ビルドで有効な引数を渡すと `NotImplementedError` になります。CI の debug と BM preflight は有効にします。新しい Ruby bytecode はありません。

## 呼び出し元と拒否条件

ファームウェアに組み込む `selftest/coordinator.rb` の VM に限り、C binding が呼び出しを許します。他の task や子 task からの呼び出しは `RuntimeError` です。Ruby から変更可能な task 名や再利用可能な VM ID ではなく、起動時に登録した VM のアドレスで照合します。その組み込み task は試験コードを含む現行の構成で解放・再割当てしません。権限を後から付ける Ruby API はありません。

次の場合は待たずに `RuntimeError: Device busy` を返します。

- BLE 接続中、接続と advertising 停止が競合した場合、または DFU への reset が保留中。固定構成では MCUmgr の BLE 処理も Ruby と同じ foreground で走ります。
- 製品 storage の初期化、書き込み、削除、または下位 storage の処理中。retention fixture を含むビルドでは常に拒否します。
- ADC の要求を保持中、PWM が DMA を使用中または停止中、アプリ UART を開いている場合、または Button 1 を押している場合。
- I2C の転送中、または中断した転送の STOP が完了していない場合。I2C を開いているだけなら拒否しません。
- SPI の転送中、または中断した転送の STOP が完了していない場合。SPI を開いているだけなら拒否しません。

WDT30 は入口でも動作させます。nRF54L15 は System OFF に入ると WDT を停止・無効化します。WDT を復帰源にせず、復帰後は通常起動時に WDT を開始します。

## 固定版 SDK での停止と復帰

NCS v3.3.0 / BM v2.0.1 の S115 に `sd_power_system_off` はありません。advertising を停止してから `nrf_sdh_disable_request()` で SoftDevice を無効化します。HFXO が動作中なら XOSTOP を発行し、停止を確認します。停止手順を開始した後に SoftDevice または HFXO の停止を確認できなければ、動作途中の状態で Ruby に戻さず cold reset します。

GRTC のアプリ側タイマーを止め、DK の Button 1 を pull-up 入力として使います。GPIO の latch を消してから active-low の `SENSE_LOW` を設定します。通常の Button が使う GPIOTE の両エッジ検出は使いません。固定 Zephyr の `sys_poweroff()` は reset reason をクリアして `NRF_REGULATORS.SYSTEMOFF` を設定します。

Button 0（P1.13）は、MCUboot が [DFU モードに入るとき](../dfu/single-bank-dfu.md)に使うため、復帰には使いません。System OFF が有効な構成では Button 1 を復帰用に予約します。既存の Ruby コードでも、`GPIO` や `Button` で Button 1 を指定すると、ピンの指定形式によらず `RuntimeError: Pin is reserved` になります。P2 診断は Button 1 を除く3つを監視します。無効な構成では Button 1 も通常どおり使えます。

成功時に実機の API は戻りません。電源停止直前にボタンを押した場合は、すぐに復帰することがあります。復帰は reset です。Ruby の継続実行や RAM の保持は提供しません。起動時は既存の書式で reset reason を記録し、OFF ビットがあれば別の行に `System OFF wake` を出します。その後、reset reason をクリアします。GPIO 以外のハードウェア復帰源（例: pin reset、デバッガー）の存在は変わりません。

[S115 移行資料](https://github.com/nrfconnect/sdk-nrf-bm/tree/v2.0.1/components/softdevice/nrf54l/s115/doc)、[nRF54L15 System OFF の条件](https://docs.nordicsemi.com/r/bundle/ps_nrf54l15/page/pmu.html-unique_1139880052)と[WDT の仕様](https://docs.nordicsemi.com/r/bundle/ps_nrf54l15/page/wdt.html-topic)を参照してください。

## 検査の範囲

Wasm fake は受理を記録して `nil` を返すだけで、Wasm、task、タイマーは停止しません。引数エラー、他 task の拒否、busy、再試行を検査します。BM preflight は pin と停止処理のコンパイル・リンクを検査します。DK の電流、起床経路、MCUboot を経由した reset reason、BLE や storage との同時操作は実機で未確認です。
