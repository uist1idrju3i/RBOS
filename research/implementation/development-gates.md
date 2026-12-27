# P2 の開発・証拠検査

[調査索引](../README.md) / [checklist](checklist.md#p2-native-api-と資源) / [実機受け入れ](p2-acceptance.md)

P4/A1 の [受け入れ条件・PR・証拠区分の対応表](p4-host-acceptance.md)も参照してください。PR #50 の evidence で四 profile の layout PASS を確認しました。空・製品 Button の RAM 分類は Wasm の限定計測で、実機の pointer、high-water、OOM 後の復旧、DFU、FLASH segment の RWE は Phase B に残します。

P2 の振り返りを受け、SDK の事前照合、API 契約と試験在庫、成果物検査、時間依存試験の完了条件を CI に組み込みました。Ruby API・board の契約と firmware の版は変更しません。

## 1. SDK と BM の事前照合

新しい周辺機器の実装を広げる前に、[BM build 環境](bm-build.md)で次を実行します。出力先には、repo と SDK workspace の外にある、まだ存在しない directory を指定します。既存 directory は削除しません。

```sh
tools/bm-build/preflight.sh "<workspace>" "<new-build-directory>"
```

- `check-workspace.sh` で [固定 module](../../tools/bm-build/modules.txt) の path・SHA・clean な作業状態を照合します。
- 通常 firmware と同じ Kconfig・board overlay を使い、生成 DT の Zephyr GPIO/GPIOTE node の削除、RBOS pin metadata、LED/Button alias と極性を検査します。
- S115、DPPI/PPIB/GRTC、GPIOTE20/30、SAADC、UARTE20、IRQ 番号・優先度を compile-time assertion で照合します。オプションの [NFC Type 2 タグ](nfc-api.md)も有効にし、BM の IRQ 設定と、T2T ライブラリおよび NFCT handler のリンクを検査します。
- `preflight.c` が固定 SDK の GPIO/GPIOTE/SAADC、S115 温度 API、PSA 乱数 API を compile/link します。GPIO の設定保存には port decode と `PIN_CNF` を使います。乱数は PSA の初期化と CRACEN CTR_DRBG の設定・リンクを確認します。

これは VM を含まない検査用 application です。生成 image を DK に書き込んではいけません。probe は実 peripheral を動かす試験ではなく、通常 backend の build と実機検査を置き換えません。SDK API や予約を追加する場合は、この probe も同じ変更で更新します。

firmware CI は一つの preflight job の成功後に debug/release/stress/oom/ble を build します。手動の release workflow も同じ事前検査を使います。

## 2. API 契約と試験在庫

正本は [api-contracts.json](api-contracts.json) です。class の共通契約を `defaults`、method ごとの引数・戻り値・実行 suite を `contracts` に置きます。結合後の各契約には次を必須とします。

| 項目 | 記録する内容 |
|---|---|
| arguments / returns / keywords | 省略、nil、誤型、範囲、単位、例外、未知 keyword と backend の副作用 |
| effects / waiting / busy | 物理電位、同期・協調待機、queue と後発要求の扱い |
| cancellation / cleanup / reuse | 取消し、停止確認、部分解放の再試行、task 終了と旧 event/result の抑止 |
| abnormal / lifetime | 実在する試験と assertion の目印 |
| hardware | host/Wasm では確認できない実機限定の項目 |

```sh
python3 tools/mrubyc-wasm/check-contracts.py
python3 -m unittest discover -s tests/check-changes
tools/mrubyc-wasm/check.sh
```

在庫 checker は RBS の method/alias と契約を双方向に照合し、共有 C/Ruby にだけ追加された class/method も拒否します。内部 lease class・内部 method は理由と名前を明示します。これは認可機構ではありません。新しい API は RBS・契約・異常系と寿命の試験を PR 前に揃えます。

必須の回帰には `Temperature.read(unexpected: nil)` の backend 前の拒否、ADC の STOPPED/DMA buffer、Button の部分解放 retry と stale generation、task 終了・VM ID 再利用を含みます。Float 無効は binding の host 検査だけであり、固定 vendor の Float 無効 VM は動作確認済みではありません。

関連する API 判断は、引数・戻り値・待機・所有を一緒に整理します。ただし未決の判断は一つずつ、選択肢と推奨理由を添えて確認し、実装で勝手に決めません。

## 3. 成果物の再利用可能な検査

build の終了値を保持する `pipefail` 環境で全 build log を保存し、次のように証拠へ含めます。収集は clean な source から行います。この debug の例では、[CI と同じ debug 構成](bm-build.md#build)で作った成果物を使います。

```sh
tools/bm-build/collect-evidence.sh "<workspace>" "<build-directory>" "<new-evidence-directory>" "<build.log>"
python3 tools/bm-build/verify-evidence.py "<evidence-directory>" --profile debug --revision "$REVISION" --expect-storage debug --expect-system-off debug --expect-nfc debug --expect-i2c debug --expect-spi debug
```

CI では debug だけで製品 storage を有効にするため、上の例では `--expect-storage debug` を指定します。製品 storage が無効な成果物を検証するときは、この引数を省略します。

`REVISION` は期待する source の完全な40桁 SHA です。image 版は checkout の `firmware/VERSION` と照合し、別の版なら `--version X.Y.Z+TWEAK` を明示します。検査結果は JSON と終了値で返します。

bytecode manifest の schema 4 では UART、I2C、SPI の bytecode が必須です。schema 1〜3 の証拠も、従来どおり検査できます。

検査対象は source SHA と dirty 状態、固定 SDK/module の path と SHA、checksum の完全性、MCUboot header の magic・長さ・版・flags、profile 別の `.config`、秘密鍵の file/content 不在、symlink と危険な checksum path、map と build log の使用量、IRQ vector です。IRQ 213/219/269 は map の `saadc_irq` / `button_irq20` / `button_irq30` の Thumb address と照合します。

bytecode は manifest の全 symbol を ELF32/ELF64 の symbol table から取得し、address・size・section と実 byte を検査します。固定 section 名には依存せず、map の Memory Configuration にある FLASH region の範囲内、file-backed な allocated section、`SHF_WRITE` が立っていないこと、生成 bytecode と ELF の byte 一致を必須にします。RAM 上の `.data` の load address が FLASH にあるだけでは通過しません。FLASH address をコード内に固定しません。

収集時の `bytecode-layout.py` が失敗すると evidence の収集も失敗します。配置 report は `firmware/bytecode-layout.json` に対象 symbol の address・size・section metadata・byte hash と FLASH region だけを保存し、ELF 全体はコピーしません。verifier は report の必須項目・在庫・範囲・section flags を再検査し、map の symbol address、manifest の bytecode、署名済み image の当該範囲を照合します。report 自体も `SHA256SUMS` の対象です。元 ELF の section metadata は収集時に検査する証拠であり、元 ELF を保存せずに独立再抽出する機能や暗号学的な証明ではありません。

BM の既存 linker は FLASH を含む `PT_LOAD` に RWE を付けます。これは section の writable 判定とは区別し、対象 section の `SHF_WRITE` と実行時 address の FLASH 内配置を gate とします。この検査は CI の全構成で実行します。Wasm の段階別 RAM 分類は [test 専用 harness](../../tools/mrubyc-wasm/README.md#ram-の段階計測)を参照してください。ARM の RAM 測定とは扱いません。

RAM は Memory Configuration の容量ではなく、RAM origin から最後の output section の終端までで計算します。FLASH は `_flash_used`、分類は text/rodata/data/bss/noinit です。build log は sysbuild の `firmware` block だけを選び、loader/installer の表と取り違えません。

全構成をまとめて確認する場合は、各 directory を `firmware-evidence-<profile>-<revision>` の名前で一つの親 directory に置きます。一つでも欠けていれば検査に失敗します。全構成がそろっていれば、debug との差分も返します。

```sh
python3 tools/bm-build/verify-evidence.py "<evidence-parent>" --revision "$REVISION" --expect-storage debug --expect-system-off debug --expect-nfc debug --expect-i2c debug --expect-spi debug --baseline "<baseline-parent>"
```

`--expect-system-off debug`、`--expect-nfc debug`、`--expect-i2c debug`、`--expect-spi debug` は、CI と同じく debug だけで各機能が有効なことを照合します。I2C は IRQ 199、SPI は IRQ 200 のベクタも照合します。過去の成果物や別の構成を検査するときは該当する引数を省略できます。

`--baseline` は checksum を検査した過去の同名 profile との map 差分を返します。`--expected-sizes` には `{"debug":{"flash":140036,"ram":85536}}` のような比較用 JSON を指定できます。この数値は形式例で、現在値や許容量の指定ではありません。全構成を検査する場合は、比較に指定したデータも全構成分を用意します。差分だけで自動的に安全と判定せず、stack/pool と実機条件を別に評価します。

従来の三引数の収集も残しますが、build log のない証拠は新 verifier の完全検査には使えません。署名の暗号学的検証、source と binary の再現性、書込み・更新成功を証明する機能ではありません。release の本番鍵を使う手動 workflow は、PR の一時試験鍵による release build と区別します。

## 4. 時間と完了条件

ADC の取消し・idle 回収、Button の setup・再利用・通知、peripheral 診断の反復は、状態の変化か deadline を待ちます。例外・期限切れでも `ensure` で fixture task を削除し、foreground 回収を進めます。診断 fixture は Button#poll の結果を試験内で観測し、edge 消費前に次の level を注入しません。製品 API は変更しません。

短い scheduler yield、負荷用 sleep、fairness や Mutex の不進行を観測する時間窓は完了待ちではないため維持します。suite 全体にも30秒の期限を設けます。正常 suite は exit 0 だけでは合格にせず、在庫にある全 PASS 行を要求します。意図的な失敗 fixture は別経路で終了値と診断を照合します。

| JSON の状態欄 | 合格として言えること | それだけでは言えないこと |
|---|---|---|
| implementation | 契約・RBS・共有 binding・必要な試験在庫が対応する | runtime/実機の成功 |
| host_wasm | host 試験と、必須 PASS を含む Wasm 実行が成功する | nRF の IRQ/DMA・電気特性 |
| bm_build | preflight・全構成の build・成果物検査が成功する | DK の受け入れ |
| real_hardware | 実機手順の全項目に証拠がある | build 成功による代用 |

checker は担当外の段階を `NOT_RUN` / `NOT_EVALUATED` とします。`check-p2-log.py` の診断が PASS でも、精度・stress・pool/stack・SDH 回復等を別途確認するため `real_hardware` は `INCOMPLETE` のままです。全体の受け入れは [P2 実機手順](p2-acceptance.md)で判断します。

## DK 試験の証拠をまとめる

試験ごとに使用した HEX、ソースの完全な commit SHA、書き込み前に記録した HEX の SHA-256、シリアルログを手元に保存します。試験名には機器の識別情報を使いません。ログ原本は公開せず、共有前に機密情報がないか確認します。

試験一覧を次の形式で保存します。例は未実施の試験です。実施後は `inputs` に、`revision`、`image`、`image_sha256`、`log` を持つオブジェクトを入れます。パスは一覧ファイルを基準に指定します。

```json
{
  "schema": 1,
  "trials": [
    {"id": "debug-boot", "kind": "selftest", "inputs": []},
    {"id": "adc-reference", "kind": "p2", "inputs": []}
  ]
}
```

- `selftest`、`stress`、`oom` は既存の P1 判定を使います。stress は完全接続の負荷窓が合計300秒以上必要です。
- `p2` は、必要に応じて試験項目の `limits` と `p1_12` に [P2 実機手順](p2-acceptance.md#log-の検査)の各 JSON オブジェクトを入れます。
- `saturation` は一件、`retention` は seed、verify の順に二件の入力を指定します。それぞれ [A7 fixture の手順](a7-fixtures.md)に従います。
- `wdt` は一つのログに複数回の app 起動と各起動の reset reason を記録し、2回目以降に watchdog のビット（DOG0 または DOG1）が出たかを検査します。これは [WDT fault の試験](../../firmware/README.md#wdt-fault-検査)の一部で、timeout の精度や reason の clear は別に確認します。

```sh
python3 tools/bm-build/check-dk-evidence.py trials.json > dk-report.json
```

結果には HEX とログの SHA-256、各試験の判定を記録します。入力が空の試験は `NOT_RUN` です。一覧にある全試験のログ検査が PASS なら終了値0、失敗・未実施・判定不足があれば1、ファイルを読めない場合や HEX の SHA-256 が一致しない場合は2です。ハッシュは指定したファイルの照合に使い、実際に書き込んだ image の証明にはなりません。実機受け入れはこの集約結果だけで完了としません。
