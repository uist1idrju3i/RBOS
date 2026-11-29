# UART の使い方と対応範囲

[調査索引](../README.md)

RBOS は nRF54L15 DK の UARTE30 を、P0 ヘッダーの **P0.00（TX）と P0.01（RX）** で使います。通信は 8 data bit、parity なし、1 stop bit（8N1）です。RTS/CTS は使いません。console の UARTE20 は従来どおりで、外部 ADC、GPIO/Button、PWM の pin は変更しません。

UARTE30 は SoC の P0 にしか接続できません。P0 ヘッダーの残りは VCOM0 の RTS/CTS（P0.02/P0.03）と Button 3（P0.04）です。VCOM や既存用途と結線を共有しない pin 対はありません。

UART backend は既定で無効です。有効にするには、BM の build に `-DEXTRA_CONF_FILE=<RBOS のパス>/firmware/uart.conf` を渡します。有効時だけ UARTE30 と P0.00/P0.01 を予約します。無効時は GPIO allow-list に登録したピンを従来どおり使えます。`UART.new` は `NotImplementedError` を送出します。

## API

| 呼び出し | 動作 |
|---|---|
| `UART.new(unit = nil, baudrate: 9600, timeout: 1000)` | `nil` または `30` で UARTE30 を選びます。速度は 9600、19200、38400、57600、115200 baud。`baud:` は別名で、`baudrate:` と同時には指定できません。 |
| `write(data)` | String の先頭から最大256 byte を送信用の固定領域へコピーし、その byte 数を返します。前の送信が進行中なら 0。線上での送信完了は `flush` で確認してください。 |
| `read(count)` | 0〜256 byte を指定します。指定した長さまで待ちます。時間切れなら、最後の確認時に受信領域にある分を指定長まで読み取り、それ以上は待ちません。1 byte も届かなければ空 String です。 |
| `read_nonblock(count)` / `bytes_available` | 前者は待たずに取得可能な byte だけを String で返し、後者は読み出せる byte 数を返します。 |
| `flush` | 線上での送信完了を待って nil を返します。時間切れなら停止を要求して RuntimeError を送出します。送信済みの byte は取り消せません。 |
| `close` | 送受信の停止を要求し、nil を返します。繰り返し呼べます。 |

`timeout:` は RBOS 拡張で、`read` と `flush` に対する 0〜60000 ms の待機上限です。0 は待機しません。待機中は他の task が実行できます。処理が再開する実時刻は scheduler に依存します。未知 keyword・引数個数は ArgumentError、型違いは TypeError、未対応の unit・速度や範囲外の値は RangeError です。I/O と `close` は取得した task が行います。二重取得、別 task からの操作、閉じた instance の I/O、ドライバーの異常は RuntimeError です。

実機では到着時刻を byte ごとに記録しません。最後の確認時に受信領域にあれば、期限の直前に届いた byte と直後に届いた byte は区別せずに返します。

RX 領域は256 byte です。満杯の間に届いた byte は破棄し、次の読み出しまたは `bytes_available` でエラーを通知します。受信と送信には静的 DMA 領域を使います。close、参照消失、task 終了時は停止を確認してから pin の設定を戻します。確認前の再取得は RuntimeError になるため、別の tick で再試行してください。通信条件の変更、pin 指定、行単位 I/O、任意の parity やフロー制御は今回の対応範囲外です。

単発の 1 byte も読み出せるよう、`nrfx_uarte_rx_buffer_set` で二つの DMA 領域を交互に渡し、1 byte ごとに転送を完了します。固定版の nrfx は `NRFX_UARTE_RX_ENABLE_CONT` で `ENDRX → STARTRX` のショートカットを使えますが、短い領域では次の領域を設定する前に受信済みのデータを上書きするおそれがあります。領域を長くするだけでは、単発の 1 byte を領域が満ちる前に取り出せません。

このため、現在は割り込み処理で次の転送を始めます。転送の再開が遅れてハードウェアの 5 byte FIFO があふれると、データを取りこぼすおそれがあります。115200 baud の連続受信で取りこぼさないことは未確認です。後日の DK 試験では BLE 負荷をかけた状態でも確認します。

## DK でループバックを試す

1. DK を USB で接続し、nRF Connect for Desktop の **Board Configurator** で対象 DK を選びます。
2. **VCOM0（Serial Port 0）の TXD/RXD の接続を無効化**し、設定を適用します。アプリの版によって表示名は異なります。VCOM1 は console 用なので変更しません。ターミナルを閉じるだけでなく、デバッガとの接続を切り離してください。
3. P0 ヘッダーの P0.00 と P0.01 をジャンパで結びます。GND や電源 pin には接続しません。
4. DK 用 firmware に次の Ruby task を組み込み、書き込んでから、console（VCOM1）で `UART loopback: PASS` を確認します。

```ruby
uart = UART.new(30, baudrate: 9600, timeout: 1000)
begin
  payload = "RBOS\x00UART"
  raise "UART write failed" unless uart.write(payload) == payload.bytesize
  uart.flush
  raise "UART loopback mismatch" unless uart.read(payload.bytesize) == payload
  puts "UART loopback: PASS"
ensure
  uart.close
end
```

試験後はジャンパを外してから、必要に応じて VCOM0 の接続を戻します。ホストの Wasm fake は byte 列、部分転送、timeout、停止と所有権を検査します。BM preflight は pin と SERIAL30 の競合を検査します。実機の結線、波形、負荷による取りこぼしは未確認です。

### 出典

- Nordic: [GPIO interface](https://docs.nordicsemi.com/r/bundle/ug_nrf54l15_dk/page/ug/nrf54l15_dk/hw_desription/connector_if.html)、[Virtual serial ports](https://docs.nordicsemi.com/r/bundle/ug_nrf54l15_dk/page/ug/nrf54l15_dk/program_debug/virtual_serial_ports.html)、[UARTE instances](https://docs.nordicsemi.com/r/bundle/ps_nrf54l15/page/uarte.html-topic)
- [MPIG UART 日本語版（固定版）](https://github.com/mruby/microcontroller-peripheral-interface-guide/blob/514497cfe184edda842f4410cd0eaee1acbdfb9c/mruby_io_UART_ja.md)。Copyright 2023 mruby forum committee / Kyushu Institute of Technology / Shimane IT Open-Innovation Center、[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。RBOS の対応範囲・拡張を上記のとおり記載しました。
