# PWM の使い方と対応範囲

[調査索引へ戻る](../README.md)

nRF54L15-DK の LED3（P1.14）を PWM20 のチャネル0で制御します。ほかの pin と複数出力には対応しません。pin は `46`、`"P1.14"`、DT ノードラベルの `:led3` のいずれでも指定できます。

```ruby
pwm = PWM.new(:led3, frequency: 440, duty: 25)
begin
  pwm.period_us(2_000)
  pwm.pulse_width_us(300)
ensure
  pwm.close
end
```

## 引数と出力

| 呼び出し | 動作 |
|---|---|
| `PWM.new(pin, frequency: ..., duty: ...)` | 周波数を指定すると出力を開始します。`freq:` は `frequency:` の別名です。周波数を省略すると low のままです。デューティ比の初期値は50%です。 |
| `frequency(hz)` | Integer または Float の Hz。正値は約30.52〜500,000 Hz で、最も近い整数 µs の周期に丸めます。 |
| `period_us(microseconds)` | Integer の µs。2〜32,767 µs の周期を選びます。 |
| `duty(percent)` | Integer または Float の0〜100%。0% は low、100% は high を保ちます。 |
| `pulse_width_us(microseconds)` | 負でない Integer の µs。周期を超える値は100%にします。周期の設定前や停止中は RuntimeError です。 |
| `close` | RBOS の拡張です。停止を要求して instance を閉じます。繰り返し呼べます。 |

`frequency(0)` と `period_us(0)` は出力を low に戻します。周波数や周期を変えてもデューティ比は維持します。各 instance method の戻り値は `nil` です。指定値は実効周波数や精度の保証ではありません。

未知の keyword、周波数の別名の重複、pin の未知ラベルや不正表記は ArgumentError、型違いは TypeError、範囲外や有限でない数値は RangeError です。非対応の pin、使用中の資源、ドライバーの失敗、閉じた instance の再設定は RuntimeError になります。

## 所有権と停止

LED3 は他のプログラムからも GPIO として使えます。PWM を開く前に LED3 を入出力として設定していた場合は、`GPIO::HIGH_Z` にしてから開きます。PWM が所有する間、GPIO の操作や別の PWM の取得は RuntimeError になります。既定の診断 task は LED3 を使いません。

設定メソッドは出力の停止を待ちません。動作中の設定変更は周期の終わりで停止を要求し、保守処理が STOPPED を確認してから最新の設定を適用します。その間に別の task は実行できます。停止を確認するまで pin と静的 RAM の DMA 値を保持し、上書きしません。停止通知が来ない場合は pin を他に渡しません。

instance を操作できるのは開いた task だけです。保守処理は、close の要求、参照の消失、task の終了のいずれかを確認すると回収を始めます。同じ task をすぐ再起動しても、停止をまだ確認できない場合、`PWM.new` は待たずに使用中の RuntimeError を返します。停止確認後に pin の設定が戻るため、GPIO で再利用したり、`PWM.new` を再試行したりできます。

## 検査と出典

- Wasm fake では設定値と失敗時の状態、GPIO との排他、task を再起動した直後の停止待ちと停止確認後の再利用を検査します。
- BM preflight は LED3 の DT 選択、他用途の pin、PWM20 の二重初期化を検査します。実効波形、停止時の出力、負荷時の影響は実機で別に確認します。

固定版 BM SDK の PWM サンプル（`vendor/sdk-nrf-bm/samples/peripherals/pwm/src/main.c:17-20,40-51`）は、PWM20/21/22 が P1 と同じドメインに属すると説明し、PWM20 で LED1 と LED3 を駆動します。RBOS は既定の診断を妨げない LED3 だけを選び、PWM IRQ を使いません。

公開 method の意味は [MPIG 固定版の PWM](https://github.com/mruby/microcontroller-peripheral-interface-guide/blob/514497cfe184edda842f4410cd0eaee1acbdfb9c/mruby_io_PWM_ja.md)に基づき、RBOS の pin、丸め、例外、所有権を加えて要約しました。原資料は CC BY 4.0。Copyright 2023 mruby forum committee / Kyushu Institute of Technology / Shimane IT Open-Innovation Center。
