# BLE 広告と GATT

[調査索引](../README.md) / [BM のビルド手順](bm-build.md)

nRF54L15-DK の Ruby API で、既存の BLE 広告の名前と manufacturer data を更新できます。GATT サーバーには、読み取りと通知に対応する characteristic を1つ追加します。MPIG にない RBOS 拡張です。既定では無効です。有効にするには、ビルド時に `EXTRA_CONF_FILE` へ `firmware/ble.conf` を追加します。

## Ruby API

```ruby
BLE.advertise(name: "RBOS Sensor")
begin
  BLE.value = "ready"
  if BLE.connected? && BLE.subscribed?
    BLE.notify
  end
ensure
  BLE.close
end
```

| メソッド | 契約 |
|---|---|
| `BLE.advertise(name:, manufacturer_data: nil)` | 広告を更新し、呼び出した task が所有します。所有 task は設定を更新できます。成功時は `nil` です。 |
| `BLE.value = bytes` | 所有 task が、読み取りと次の通知に使う値を設定します。指定した String を返します。空と NUL を含むバイナリを許可します。 |
| `BLE.connected?` / `BLE.subscribed?` | 接続と、接続中のクライアントが通知用 CCCD を有効にしたかを、それぞれ真偽値で返します。別 task からも確認できます。 |
| `BLE.notify` | 所有 task が現在値の通知を要求します。送信キューが要求を受理すれば `true`、未接続・未購読・キュー満杯・SMP 優先時は `false` です。送信完了を待ちません。 |
| `BLE.close` | 所有 task が値を空にして、広告を起動時の設定へ戻します。未使用時も `nil` を返します。接続を切らず、受理済み通知は取り消しません。 |

無効構成では `NotImplementedError`、違う task の所有物を操作した場合や所有なしで値の更新・通知を要求した場合は `RuntimeError` です。型が異なれば `TypeError`、長さが範囲外なら `RangeError` です。所有 task の終了を保守処理が検知すると、`close` と同じ処理を行います。ドライバーが復元に失敗した場合は所有権を解放せず、終了済みなら次の保守処理で再試行します。ドライバーによる中断時は、値の消去まで進んでいる場合があります。

### 広告の長さ

名前は表示可能な ASCII で1〜26バイトです。manufacturer data はバイナリの String で、先頭2バイトを Bluetooth SIG の Company Identifier として little-endian で渡します。残りは製品データです。指定する場合は、名前と String 全体の合計を24バイト以下にしてください。legacy 広告の31バイトから、Flags の3バイトと、名前・manufacturer data の種類と長さを示す各2バイトを引いた値です。省略または `nil` なら manufacturer data の項目を広告に含めません。

### UUID・読み取り・通知

- サービス UUID は `f6430001-849d-4d7a-b3de-45cfe2707025`、characteristic UUID は `f6430002-849d-4d7a-b3de-45cfe2707025` です。SoftDevice では共通の 128 bit base UUID を1枠登録し、16 bit の差分で2つを区別します。サービスは起動時に登録し、UUID は Ruby から変更できません。接続後の service discovery で取得します。
- 値は0〜20バイトです。既定の ATT MTU 23 から通知用の opcode と handle の3バイトを引いています。S115 の既存 MTU 上限247は変更しません。MTU が大きくなってもこの characteristic の上限は20バイトです。
- 値の読み取りと通知用 CCCD は認証なしです。値のリモート書き込みは許可しません。値と広告に秘密情報を入れないでください。MCUmgr の権限と reset 処理は別です。

## MCUmgr と DFU

SoftDevice の初期化、接続、広告の再開は既存の経路を使います。Ruby は既存の広告セットのデータだけを更新します。Flags と scan response 内の SMP service UUID は保持します。BLE Ruby API が有効なときは、scan response で SMP の UUID だけを不完全な一覧として返します。128 bit UUID を2つ載せると、項目の長さと種別の2バイトを含めて34バイトになり、legacy scan response の31バイトに収まりません。Ruby 用のサービスは接続後の GATT 探索で見つけます。無効な構成と、別イメージで動く MCUboot の DFU 広告は変更しません。

通知キューは S115 に最低2件を要求し、Ruby は同時に1件までとします。接続内で独自 characteristic の CCCD 以外に書き込みがあった後は、切断されるまで Ruby の通知より既存サービスを優先します。Ruby が先に積んだ1件の完了を SMP reset の応答完了として扱わないよう、S115 の通知完了件数から分離します。Ruby は通知を自動再送しません。切断で接続と購読状態を失い、次の接続の購読はクライアントが設定します。

## 検証

Wasm fake は広告のバイト列、値、通知の受理、購読、送信待ち、SMP 優先、ドライバー失敗を再現します。BM preflight は `ble.conf` を含み、S115 の API と既存の SMP・広告を同時にリンクします。firmware CI の `ble` 構成は `ble.conf` で通常ファームウェアをビルドし、設定とリンクを照合します。実機では、初期化時の SoftDevice RAM 要求、scan response、read・notify と write 拒否、再接続、通知直後の SMP reset と DFU の完了を確認してください。
