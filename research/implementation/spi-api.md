# SPI API

[調査索引](../README.md) / [MPIG の SPI 契約](../io-api/serial-buses.md#spi)

既定の DK イメージは SPI を無効にし、ピンを割り当てません。SPI を使うビルドでは `firmware/spi.conf` を追加し、DT overlay の `rbos_spi_port` に SCK・MOSI・MISO を指定します。ピン番号は `port * 32 + pin` です。検査用の `firmware/boards/spi-test.overlay` は製品の配線を指定するものではありません。

CS は `SPI` が操作しません。必要な CS ピンを基板の GPIO として登録し、転送の前後に Ruby の `GPIO` で操作します。複数の操作を一つの CS 区間にまとめるかどうかや、例外時の CS 解除は利用側が決めます。アクティブ Low のデバイスを接続する場合は、GPIO 初期化時にも選択されない回路・手順を用意します。

## 転送と所有権

| 操作 | 契約 |
|---|---|
| `SPI.new(id = nil, unit:, frequency:, mode:, first_bit:)` | unit は 22 のみ。既定は 1 MHz、mode 0、`SPI::MSB_FIRST`。 |
| `setmode` | 待機中の転送がないときに指定した項目だけ変更します。 |
| `write(*outputs)` | 整数、整数配列、文字列を順に送信し、`nil` を返します。 |
| `read(count)` | `count` バイト分の 0 を送信し、同時に受信した文字列を返します。 |
| `transfer(outputs, additional_read_bytes = 0)` | 出力と同時に受信します。追加読み取り分は 0 を送り、全受信データを文字列で返します。 |
| `close` | 転送中なら停止を要求し、所有権を解放します。 |

対応する周波数は 250/500 kHz と 1/2/4/8 MHz、mode は 0〜3、bit 順は MSB または LSB です。整数の出力は 0〜255、1回の転送は追加読み取り分も含め最大256バイトです。空の転送はバスに触れません。途中までしか送受信できなかったときは `RuntimeError` になり、部分データは返しません。

開いた task だけが操作できます。転送待機中は他の task が動き、1秒で時間切れになります。時間切れ、所有 task の終了、最後の参照の破棄でも利用を終了します。close は STOPPED を最大1 ms 待ち、完了しなければ再オープンを拒否します。遅れて STOPPED が届くと保守処理が周辺回路とピンを解放し、次に開けます。System OFF は転送中と STOPPED 待ちの間は拒否します。

## 資源と検査

固定 SDK の nRF54L15 アプリケーションヘッダーは SPIM22 を SERIAL22（IRQ 200）に割り当てます。RBOS は優先度7を使います。S115 のイベント割り込み（SWI01）、予約 GRTC 割り込み、BM console（SERIAL20）、TWIM21、UARTE30 とは別です。SPIM22 の転送に DPPI/PPIB チャネルは割り当てません。SERIAL22 の別機能や、登録済み GPIO と同じピンを使う構成はビルド時に拒否します。

- `implementation`: [C binding](../../src/rbos/spi_binding.c)、[SPIM backend](../../src/platform/nrf/spi.c)、[RBS](../../sig/spi.rbs)。
- `host_wasm`: 送受信、0 の出力、引数、異常、所有者と取り消しを [fake の検査](../../tests/mruby/spi.rb)で確認します。
- `bm_build`: [preflight と証拠検査](development-gates.md)で固定 SDK の API、ピン競合、署名済みイメージの IRQ 200 を確認します。
- `real_hardware`: 実機は未確認です。SCK・MOSI・MISO・CS の波形、スレーブとの通信、停止と S115 併用は DK で別途確認します。
