# nRF54L15-DK の I2C

## 有効化とピン

既定の DK イメージは I2C を無効にし、ピンを割り当てません。I2C を使うビルドには `firmware/i2c.conf` と、`rbos_i2c_port` に SCL・SDA を指定する DT overlay を追加します。ピン番号は `port * 32 + pin` です。`firmware/boards/i2c-test.overlay` の P1.05/P1.06 は CI の例で、製品の配線を指定するものではありません。外部プルアップ抵抗と電圧は接続先に合わせます。

TWIM21 の IRQ 199 は UART や SPI とは共用できません。ビルドは GPIO/Button、外部 ADC、PWM、コンソール、UART、NFC と重複するピンを拒否します。Ruby の `scl_pin:` / `sda_pin:` での変更は非対応です。

## Ruby API

```ruby
bus = I2C.new(frequency: 400_000)
begin
  chip_id = bus.read(0x50, 2, 0x01)
ensure
  bus.close
end
```

- `I2C.new` の unit は省略、`nil`、または `21`。既定は 100 kHz で、400 kHz も指定できます。`freq:` は `frequency:` と同じ意味です。
- `write(address, *outputs)` は書き込んだバイト数を返します。`read(address, count, *outputs)` は String を返します。先に送るデータがある場合は STOP を挟まず、repeated START で読みます。`write_then_read` は同じ引数順の別名です。
- アドレスはシフト前の 7-bit 値を渡します。出力には 0〜255 の Integer、その Array、またはバイナリ String を指定できます。上限は各方向 256 バイトです。アドレス NACK は転送数 0、データ NACK は短い結果になり得ます。転送するデータがなければバスに触れません。
- task ごとにインスタンスを共有せず、他の task は使用中のバスを開いたり操作したりできません。完了までは呼び出した task だけが待ちます。1 秒間完了しなければ転送を止めてバスを閉じ、`RuntimeError` を返します。閉じたバスは再度開けます。所有 task の終了でも解放します。クロック線やデータ線を相手が保持し続けるときのバス復旧は行いません。

MPIG の [I2C 仕様と対応範囲](../io-api/serial-buses.md#i2c) に沿っています。10-bit address、slave mode、raw 転送は対象外です。

## 検証

| 区分 | 確認内容 |
| --- | --- |
| implementation | 共有 binding、RBS、API 契約を照合します。 |
| host_wasm | 転送データ、短い転送、失敗、所有 task の終了と期限切れ後の再取得を検査します。 |
| bm_build | 検査用 overlay で debug 製品イメージをビルドし、IRQ と TWIM の構成を照合します。 |
| real_hardware | 未実施。100/400 kHz の波形、repeated START、NACK、STOP、S115 併用時の動作を確認します。 |

[調査索引へ戻る](../README.md)
