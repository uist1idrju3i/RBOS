# 受け入れチェックリストとリスク

チェックは、記載した条件を満たす証拠がある項目だけに入れます。複合項目で一部だけ確認した場合の内訳は [実装・検証状況](status.md)を参照してください。方針は [判断記録](../architecture/decisions.md)、実施順は [段階計画](porting-plan.md)に記載しています。

## 残る DK 試験の進め方

1. **基準イメージと計測をそろえる。** [DK の準備](dk-provisioning.md)に従い、対象イメージで起動と自己検査を確認します。[P2 実機手順](p2-acceptance.md)に沿って、Button、温度、内部三電源と外部 ADC を確認します。測定前に基準電圧と許容区間を決めます。
2. **外部配線と周辺機器を試す。** [対応範囲](../hardware/nrf54l15-dk-capabilities.md)と [資源予約](resource-reservations.md)を照合して追加設定と配線を選びます。外部 GPIO IRQ、PWM、UART、I2C、SPI を試し、波形・通信エラー・中断後の再取得を該当 API の条件で確認します。RNG、Clock、System OFF は取得、時刻精度、消費電流と復帰をそれぞれ確認します。
3. **同時動作、更新と復旧を試す。** NFC と Ruby BLE を必要な製品構成で試し、SMP と共存することを確認します。現行 app から別版への DFU、電源断からの復旧、WDT と長時間負荷は P3・P5・P6 の条件と [A7 fixture](a7-fixtures.md)に従います。製品設定を保存する ZMS 領域の保持は、[Storage API の「中断からの復旧と DFU」](storage-api.md#中断からの復旧と-dfu)に従って実機で確認します。A7 の保持試験が確認するのは、別領域の `storage0` に書いた試験データです。

試験ごとに commit、ビルド構成、DK revision、配線、測定条件、イメージとログの SHA-256 を残します。[ログと証拠の検査](development-gates.md)で判定できる項目には既存の checker を使い、波形や消費電流など checker が判定しないものは測定結果を別に残します。

## P0: 環境と target

- [x] NCS/toolchain v3.3.0、BM v2.0.1、全 module SHA を固定する。[modules.txt](../../tools/bm-build/modules.txt) と `check-workspace.sh` で照合します。
- [x] S115 target で recovery sample の build/flash を確認する。利用者が 2026-11-09 JST に起動 log と `Advertising as nRF_BM_Entry` を確認しました。nRF Connect Device Manager Android から Boot Mode=1 の reset を送り、MCUboot の再起動後に `BLE MCUmgr sample started` と `Advertising as FL_12345` を確認し、loader への切り替えも成功しました（[実機結果](dk-provisioning.md#記録表)）。
- [x] central 不使用・S115 固定の構成を維持する。`firmware/CMakeLists.txt` が他の board target を拒否し、build の `.config` で S115 だけが有効でした。
- [x] board revision、配線、認証番号を実物・公的資料で照合する。利用者が PCA10156 revision 1.0.0、`220-JP8930` と LED0 / BUTTON0 / TXD1 の背面印字を照合しました。配線の確認範囲はこの三つの pin です（[実機結果](dk-provisioning.md#記録表)）。
- [ ] erase/recover と通常 flash を分け、保存データの扱いを記録する。全体 erase なし・鍵の再準備なしで v0.1.1 の起動は確認しましたが、書き込み前後の保存データは実機で比較していません。
- [x] RBOS の CMake、Kconfig、sysbuild、board overlay、署名設定の最小構成を作る。
- [x] release/debug と秘密鍵の配置を分離する。release の鍵の検査は五つの拒否例で build の失敗を確認しました。
- [x] 全 module SHA、map、compiler 版を集める手順と script を作る。
- [x] map 等の成果物を CI の artifact として保存する。[workflow](../../.github/workflows/firmware.yml) と [収集 script](../../tools/bm-build/collect-evidence.sh) が `zephyr.map`、`.config`、`build_info.yml`、tool/compiler のバージョン、`SHA256SUMS` を `firmware-evidence-<variant>-<sha>` に7日間保存し、`.pem` と `keyfile.json` を除外します。[実行例](https://github.com/uist1idrju3i/RBOS/actions/runs/42620432714)の `firmware-evidence-debug-6d09bd5068f26c65258d9ed3da3d66ac6c84670a` は利用者が DK 書き込みに使用しました。正式 release の証拠の長期保管は、この項目の対象外です。
- [x] clean な workspace で build を再現する。同じ host の二回の debug build が byte 単位で一致しました。別 host は未確認です。
- [x] DK 上で LED、console、loader 入口を確認する。LED0 点灯、`RBOS 0.1.0+0`、BUTTON0 + RESET による `nRF_BM_MCUmgr` の広告と RESET による RBOS への復帰を利用者が確認しました（[実機結果](dk-provisioning.md#記録表)）。
- [x] 新しい DK の初回準備（erase と KMU への鍵の書き込み）を通常の書き込みと分けて手順にする。[DK の準備](dk-provisioning.md)。
- [ ] erase なしで KMU に鍵を書く手順（`x-provision-keys`）を実機で確かめる。
- [x] 同じ commit の CI とローカルの build で、debug の成果物の hash が一致することを確かめる。commit `5664b86` で app、loader、SoftDevice、`production.hex` が一致しました（[CI の実行](https://github.com/uist1idrju3i/RBOS/actions/runs/42528666949)）。

2026-11-09 JST の利用者報告を受け、P0 の受け入れ条件は満たしたと判断します（[判定の根拠](retrospective-P0.md#p0-の受け入れ判定)）。保存データの維持や erase なしの初回準備まで確認したという意味ではなく、未確認の項目は空欄のまま残します。

出典: [SDK 環境](../nrf-bm/setup-and-build.md)、[build 再現手順](bm-build.md)、[DK の準備](dk-provisioning.md)、[P0 の振り返り](retrospective-P0.md)、[ハードウェア](../hardware/nrf54l15-dk.md)。

## P1: VM と時間

- [x] vendor/mruby 4.0.0 の mrbc build・再配布方法を決める。binary は再配布せず、configure 時にコピーから `build_config/mrbc.rb` で build。`firmware/cmake/mrubyc.cmake` と [host mrbc の記録](bm-build.md#host-mrbc-と-bytecode)参照。
- [x] RITE0400 の正常・不正 bytecode の検査を作る。`tools/mrubyc-wasm/check.sh` の正常・空 Ruby・誤 version/magic/size、`tools/bm-build/check-bytecode.py` の build-time 検査、`tests/check-changes/test_bytecode.py` の拒否例を実行。`bb6e99b` の変更を含む作業木で Wasm exit 0、unittest 全12件 OK（[検査記録](retrospective-P1.md)）。
- [x] MAX_VM_COUNT、register、symbol、float、string/debug 設定を固定する。両 variant の rrt0 compile command を前処理して MAX_VM_COUNT=8、MAX_REGS_SIZE=110、MAX_SYMBOLS_COUNT=255、MRBC_USE_FLOAT=2（double）、MRBC_USE_STRING=1 を確認。debug は MRBC_DEBUG 有効、release は VM source のみ NDEBUG=1 / MRBC_DEBUG 無効。`firmware/Kconfig`、`firmware/cmake/mrubyc.cmake`、`vendor/mrubyc/src/vm_config.h:18-79,122-125` が根拠です。
- [x] pool/IREP/C stack/割り込み stack は P1 では観測値で完了とする。最終 DK log は pool 標本最大15452/65536 B、main/ISR 688/560 B。IREP 個別量・瞬間 peak・厳密な上限は未測定であり、利用者の決定により P6 の長時間試験へ移管します。
- [x] P1 自己検査で stack/pool の観測値を記録する。利用者の CI debug 実機 log は pool 最大標本11560/65536 B（17.6%）、main paint scan 688/8192 B、ISR 560/2048 B。main は256 Bの未塗布余裕を含み、厳密な使用上限ではありません（[実機結果と統計の意味](retrospective-P1.md)）。
- [x] tick、同 priority の巡回、sleep、mutex、suspend/resume を確認する。`firmware/ruby/selftest/` の全 PASS を利用者の DK log で確認。`PASS: workers joined` と `PASS: idle wakeup` も確認しました（[実機結果](retrospective-P1.md)）。
- [x] BLE 接続中の tick callback 間隔を測る。完全接続区間936..1049 µs、接続前930..1040 µs、全行 catchups=0。tick は約10000回/10秒。境界混在区間は比較から除外しました（[区間の根拠](retrospective-P1.md)）。
- [x] BLE の接続・切断後の再広告、二度目の接続、slow 広告180秒後の停止を確認する。image `f85c2fbe5456` の利用者 log で二接続と remote 終了 reason=0x13を確認。最後の切断102.890137秒→slow 112.880452秒→Idle 292.847109秒が証拠です（[修正後の実機結果](retrospective-P1.md#ble-応答修正後の-dk-証拠)）。
- [x] mruby/c の結合後に debug/release を build し、P0 からの map の増分を記録する。[部品別表と集計方法](bm-build.md#p1-の-build-結果と-map-比較)に app の FLASH/RAM 差を記録。debug は +82,444 / +78,152 B、release は +71,444 / +77,920 B でした。
- [x] Mutex owner 終了・例外・優先度差の fault test を Wasm で実行し、利用規約を文書化する。`6819755` の `tests/mruby/mutex_*.rb` と `tools/mrubyc-wasm/check.sh` が owner 終了後の保持、ensure 解放、inversion、非 owner unlock の assertion を確認しました。[採用済み規約](../mrubyc/task-scheduler.md#rbos-の-mutex-利用規約採用)参照。利用者は Wasm 試験と採用規約で十分と承認し、DK の Mutex fault 試験は行いません。
- [x] 二つの常時 ready task の負荷中に、BLE の完全接続 stats 窓の合計5分（300秒）を満たし、境界を除いた jitter と `drain_us` 最大値を保存する。利用者の決定で30分から5分へ変更しました。image `f85c2fbe5456` の [利用者 log](../../tests/check-changes/stress-connected-capture.txt) は当時の stress 条件で PASS（現在は公平性で FAIL）。完全接続400.122214秒、切断なし、tick 920..1064 µs、catchups=0、drain 最大60 µsです。旧 log の230.067537秒未達とは分けて記録します。
- [x] 同 priority spinner の公平性を比較し方針を決める。image `7217cb685dd2` の X/Y は a/b=1.005919 / 1.005926で stress PASS。利用者は X（quantum 1 tick、service sleep 10 ms）を既定に採用しました。checker は2倍超を FAIL とし、自己検査にも同基準を追加しました。[証拠と採用理由](retrospective-P1.md#xy-比較と1-tick-の採用)参照。
- [x] 公平性自己検査を含む新既定 image を DK で確認する。`ef8514585aa2` は自己検査10項目が全 PASS、a/b=1.014307、完全接続400.140059秒で stress PASS。tick 920..1064 µs、catchups=0、drain 最大70 µs、pool 標本最大15452/65536 B、main/ISR 688/560 Bでした。[最終 log と checker 全文](retrospective-P1.md#新既定-image-の最終-dk-確認と-p1-完了判定)参照。
- [x] `oom` profile で DK の OOM/abort 経路を確認する。利用者の image `3d1fd598c609` は `OOM: start` → `RBOS fatal: Ruby pool exhausted` を出し、[実 capture fixture](../../tests/check-changes/oom-capture.txt)を OOM checker で PASS と確認しました。fatal 前の stats はなく pool 上限は未計測です。
- [x] idle/deferred の進行は P1 では観測値で完了とする。DK idle wakeup は PASS、最終 stress は service 約90.8回/秒、drain 最大70 µs。一般的な進行保証・実行時間の厳密な上限は未確認であり、利用者の決定により P6 の長時間試験へ移管します。
- [x] SoftDevice priority 0/1 と GRTC channel0 を予約する。静的確認: 両 app の ZERO_LATENCY_IRQS=y / ZERO_LATENCY_LEVELS=1、3 priority bits、BASEPRI=0x40（NVIC 2以上を mask）。`firmware/src/hal/hal.c` は SDK の irq_lock と bm_timer のみを使い、直接 GRTC/channel を操作しません。bm_timer は `k_timer` を経由し、SDK の channel0 予約を維持（[根拠と確認の境界](retrospective-P1.md#達成と未達)）。
- [x] peripheral/DPPI/IRQ の予約は P1 では SoftDevice priority 0/1、GRTC channel0 と直接操作なしの静的確認で完了とする。完全な予約表の照合は未実施であり、利用者の決定により peripheral を使い始める P2 へ移管します。
- [x] SDH/SD RAM/queue は P1 では観測値で完了とする。SCHED、BM_SCHEDULER_BUF_SIZE=512を設定で確認し、最終 stress の drain 最大70 µs、旧再接続 log の148 µsを観測。利用者の決定により SDH 配送・SD RAM/queue の照合は P2、queue/drain の厳密な上限と進行保証は P6 へ移管します。

実機の証拠は旧自己検査・OOM・BLE 検査・X/Y 比較に加え、新既定 `ef8514585aa2` の最終 log です。Wasm Mutex、DK OOM、再接続・広告停止、新既定での公平性自己検査と5分 stress がそろい、承認済み closeout 条件に対して **P1 完了**と判定します。[最終結果と限界](retrospective-P1.md#新既定-image-の最終-dk-確認と-p1-完了判定)を参照してください。利用者の決定で P1 の残る4項目は観測値で完了とし、厳密な上限・進行保証は P6、予約表と SD RAM/queue の照合は P2 へ移管しました。release 実機・ERASE_NONE・保存データ検証は P5/P6 が担当します。通常更新は ERASE_RANGES_TOUCHED_BY_FIRMWARE です。

出典: [scheduler](../mrubyc/task-scheduler.md)、[設定とメモリ](../mrubyc/configuration-and-memory.md)、[IRQ](../nrf-bm/softdevice-and-interrupts.md)。

## P2: native API と資源

完了は `implementation`・`host_wasm`・`bm_build`・`real_hardware` の四段階で記録します。build/CI の成功だけで実機欄を完了にしません。[開発時の必須検査と状態の意味](development-gates.md)に従い、[API 契約・試験在庫](api-contracts.json)の異常系・寿命検査を PR 前に実行します。

GPIO/Button・Temperature・三電源 ADC の binding/backend、固定 ring と foreground 配送、RBS、Wasm fake、起動 probe を実装しました。以下のうち実装と実機確認を合わせた項目は、実機の証拠が揃うまで空欄を保ちます。[実機受け入れ手順](p2-acceptance.md)に残る操作・事前基準・log 検査をまとめました。

- [x] GPIO の Integer/String/DT Symbol 解決、物理値・mode・例外・予約 pin・所有、nRF/Wasm backend と RBS を実装する。
- [x] Button の GPIOTE20/30 producer、caller-task の poll/wait/each_event、generation と VM-independent lease の回収を実装する。Wasm で task 終了・VM ID 再利用・coalesce/overflow・close retry を検査する。
- [x] DK の debug image で P2 native setup、SW0〜SW3 の押下・解放と温度・三電源の数値表示を確認する。[実装・検証状況](status.md)に試験対象と未確認の条件を記録しています。

- [ ] P1 から利用者承認で移管: peripheral を使う前に peripheral/DPPI/IRQ の完全な予約表を対象 SoftDevice の仕様と照合する。
  - [資源予約表](resource-reservations.md)で固定 S115/MPSL/Controller の予約を照合し、nrfx の DPPI/PPIB 予約と GRTC/IRQ の build-time guard を追加しました。GPIO/Button/ADC の具体的な owner・channel・pin も反映しました。実機の競合検査は未完了です。
- [ ] P1 から利用者承認で移管: SDH 配送 model、SD RAM usage、BM queue 容量を SDK 仕様・`.config`・map・実測で照合する。P1 の SCHED/512 B設定と drain 観測値を照合完了や上限保証の代わりにしない。
  - SCHED を build 時に検査し、SD RAM と scheduler の起動診断、生成 DTS と設定抜粋の保存を追加しました。512 Bは件数ではありません。実機での必要 RAM・heap 容量・producer ごとの枯渇時動作の照合は未完了です。

- [x] console は利用者承認で UARTE20 を維持する。TX/CTS の GPIO 保護、shell/NFC 無効の build guard を追加する。実配線・電気レベルは別途実機確認する。
- [ ] native API を追加するたびに、P1 と同じ map 分類と stack/pool 観測方法で増分を記録する。瞬間 peak の捕捉や paint margin の校正は別に検証し、標本値を厳密な上限と呼ばない。
- [x] 共有 C API の argc/type/range・keyword 検査を共通 helper に集約し、return/raise・参照カウントの規約を実装する。Wasm fake で正常・引数なし・nil・誤型・境界・driver failure を試す。
  - [native 共通基盤](native-foundation.md)を全 P2 binding で使用します。GPIO/Button の寿命・失敗も host/Wasm で検査します。実機の受け入れは未完了です。
- [ ] ISR event queue を固定長 ring とし、overflow 時は newest を drop して stats に overflow counter を出す。Button edge は pin/generation ごとに coalesce し、count を保持する。実機の IRQ 競合・飽和を確認する。
  - ring、IRQ 保護、nRF producer、foreground mailbox と Ruby 通知を実装し、host/Wasm で検査しました。実機の IRQ 競合・計数・電気特性は未確認のため、この項目は空欄のままです。
- [x] 温度 API の契約を決める（class/method 名、返り値の型と単位、失敗時の例外、同期・非同期の扱い）。MPIG の六 class に温度は含まれないため、RBOS 独自の契約として決める。
  - 利用者承認済みの `Temperature.read`、Float °C、RuntimeError と同期経路を実装しました。[契約と RBS・検査の境界](temperature-api.md)を参照してください。
- [x] S115 の `sd_temp_get` を使用し、0.25°C 単位の値を換算する。MPSL が予約する TEMP を直接操作せず、app は TEMP IRQ215 を接続しない。Wasm fake で正常・引数・失敗・復帰・反復を検査する。
- [ ] 温度の校正・精度と、同期処理が他の Ruby task、BLE、tick に与える影響を DK で確認する。SDK はソフトウェア timeout/cancel を提供しない。
- [x] DVDD・AVDD・VDD の電源 ADC の公開契約を決める。内部入力の選択方法は RBOS 拡張とし、物理 pin・DT label と区別する。MPIG の `read_voltage` / `read`（Float、V）と `read_raw`（換算前の Integer）を維持し、raw 値の範囲・符号、Float 無効時、busy・timeout・driver failure、待機・所有・解放と RBS を定義する。[承認済みの入口と busy 方針、実装契約](adc-api.md)を参照する。
- [ ] SAADC の三電源（DVDD/AVDD は内部 0.9 V、VDD は主電源）と外部 P1.12 の入力切替、校正、換算を実機で確認する。nrfx_saadc、IRQ 213、EasyDMA buffer と内部・外部の排他を予約表と照合する。VDD の固定分圧比は他 SoC から流用しない。
- [ ] 電源 ADC の完了を IRQ から bounded event で foreground へ渡し、待機中も他 Ruby task と BM の保守処理が進むことを確認する。IRQ で Ruby を呼ばず、C の spin 待機だけで実装しない。
- [ ] 三電源 ADC を Wasm fake と DK で検査する。fake は入力選択・換算境界・不正入力・busy・timeout・driver failure、DK は VDD と実測電源値の比較・DVDD/AVDD の妥当性・入力切替・反復測定を対象とする。許容誤差を仕様と校正条件から事前に決め、BLE 接続中の tick・stack/pool、map 増分を保存する。[計画と根拠](porting-plan.md#p2-native-class-と値の規約)参照。binding/backend と host/Wasm は実装・検査済みですが、実機試験が未完了のため空欄のままにします。
- [x] UART 有効時は UARTE30 を Ruby UART 専用とし、shell は無効のままにする。NFC 有効時は NFCT と TIMER24 を専用とし、GRTC は既存予約を維持する。各 callback の実行 context は[資源予約表](resource-reservations.md)を参照する。
- [x] bonding は今回は採用せず、現行の非対応を維持する。将来採用時に BM_ZMS/SD backend と peer partition の予算を確保する。

## P3: C supervisor と信頼境界

[旧 system Ruby 案](a2-p3-evidence/a2-initial-proposal.md)は履歴です。[C/user-only の設計](a2-p3-design.md)を採用しました。

- [x] `RBOSSystem.service` と system Ruby を外し、VM quantum 復帰・idle・全 Ruby task 終了後から C foreground 保守を進める。host/Wasm と BM の link evidence で確認する。
- [x] LED0 を C の状態表示に予約し、BLE/boot/storage/WDT の raw 操作を Ruby に公開しない。user の peripheral は各 API と board の許可範囲に限る。
- [x] WDT30 は foreground 保守が期限内に完了したときだけ feed する。debug fatal は halt、release fatal は期限付き log flush 後に cold reboot とし、起動時に reset reason を記録して clear する。host/Wasm と BM evidence の範囲は [firmware の説明](../../firmware/README.md)を参照。
- [ ] DK で常時 ready・全 task 終了後の保守と LED0 の状態遷移を確認する。
- [ ] DK の WDT fault image で feed 停止・timeout・再起動・reset reason の記録と clear を確認する。通常 image に戻し、BLE 負荷中の正常な feed、debugger halt、debug fatal halt、release fatal の reboot を別に確認する。

Task API は変更しておらず、user task 間の干渉を制限する方針は未決定です。native memory の sandbox は対象外です。MCUmgr reset の通信認証は P5 の別項目です。

## P4・P5: 埋め込みと firmware 更新

[A1 の条件・試験・PR・証拠区分の対応表](p4-host-acceptance.md#p4-受け入れ条件と-checklist-の対応)を参照してください。複合項目の実機部分は未完了です。

- [x] 固定 mrbc で const C 配列を生成し、入力と生成物 hash を記録する。PR #47/#48 の manifest と #50 の四 profile CI evidence で照合済み。
- [x] host_wasm: const の正常・空・誤 header・VM ID 枯渇、OOM の期待する exit/診断、String 変更時の blob 不変、producer 削除後の symbol/method を検査する。PR #45/#46/#49 の suite を7.0.0で実行。
- [x] bm_build: 四 profile の manifest 全 symbol を FLASH 内・非 writable section・生成 byte 一致で照合する。PR #50 の evidence は8/8/10/5 symbols、全て PASS。
- [x] host_wasm: 空・製品 Button の IREP、symbol ID、register、TCB、String、allocator overhead、padding を6段階で計測する。[測定値と限界](p4-host-acceptance.md#wasm-の-ram-内訳)参照。ARM の high-water は未計測。
- [ ] RRAM 配置、alignment、symbol 等を含む参照の寿命を確認する。
- [ ] 全体 RAM コピーなしで正常・空・不正形式・OOM を検査する。
- [ ] String 変更で const blob が書き換わらないことを確認する。
- [x] bytecode 更新を firmware 再build と DFU のみに限定する。動的転送・保存・reload は未実装。
- [ ] firmware single-bank の GPIO/reset/retention 入口を確認する。
- [ ] app/loader/installer の容量と署名済み成果物を確認する。
- [ ] 固有 ED25519 key と KMU provisioning を用意する。
- [ ] P5: release 鍵で準備した DK に release image を書き込み、起動と通常更新を確認する。
- [ ] P5: ERASE_NONE 更新を実機で検証する。現在の成功例は ERASE_RANGES_TOUCHED_BY_FIRMWARE だけです。
- [x] P5: app の DLE TX/RX 上限を251 bytes、ATT MTU を247 bytesに設定し、相手からの要求に応答する。
- [x] P5: app の FAST → 無期限 SLOW 広告、切断後の再開と、FICR DEVICEID 由来の `RBOS_XXXX` を実装する。
- [x] P5: app に OPEN の MCUmgr OS reset 専用入口を実装し、loader の広告名を `RBOS_DFU` に固定する。
- [ ] P5: app の広告・交渉と reset → loader 遷移を DK で確認し、loader の交渉と DFU 速度を別に測る。旧 P1 の広告停止・交渉値は現行版の証拠にしない。
- [ ] P5: デバイス名を DK で確認する。nRF Connect で `RBOS_XXXX` の形の広告名が出ること、複数台の識別に使えることを記録する。
- [x] release の鍵の検査で、SDK の既定鍵を名前でなく公開鍵の比較で拒否する。改名した既定鍵の拒否と、`root-*.pem` という名前の新しい鍵の受け入れを build で確認しました。
- [ ] BOOTCONF lock 前に復旧手順と製造時の消去条件を確認する。
- [ ] 切断、不正署名、容量超過、各 write 時の電源断を試す。
- [ ] MCUmgr の OPEN default と必要 command の許可、retention clipboard の CRC/寿命・容量を確認する。[管理機能](../nrf-bm/mcumgr.md)参照。

出典: [bytecode 埋め込み](../dfu/embedded-bytecode.md)、[DFU](../dfu/single-bank-dfu.md)、[MCUboot の境界](../dfu/mcuboot.md)。

## P6: 品質と公開

- [ ] P1 から利用者承認で移管: 長時間試験で pool/IREP 等の追加確保・瞬間 peak・C/ISR stack の厳密な上限を評価する。P1 の標本値と保証できる上限を区別する。
- [ ] P1 から利用者承認で移管: 常時 ready task と BLE の長時間負荷で idle/deferred の一般的な進行保証、queue/drain の厳密な上限を評価する。

- [x] firmware CI と署名 workflow で Nordic 公式 toolchain container を digest 固定で使用する。
- [x] emscripten HAL の Ruby 検査 CI を実装する。[検査手順と実機試験の境界](../../tools/mrubyc-wasm/README.md)を明記する。
- [ ] map/size、stack/pool 使用量、長時間試験ログを保存する。
- [ ] P5 の更新・storage 設計に対し、保存データが更新前後で保持されることを P6 の実機試験で検証・保存する。通常更新の起動成功だけを保持の証拠にしない。
- [x] firmware build の成果物と SHA256SUMS を CI artifact に残す。[P0 の証拠](#p0-環境と-target)と同じ7日間の保存を確認しました。正式 release の証拠の長期保管まで完了したという意味ではありません。
- [x] 配布 evidence に third-party notice を収集し、必要な license と秘密鍵を含まないことを検査する。
- [ ] 最終的な再配布条件を照合し、正式 release の証拠の長期保管を確認する。
- [x] 文書・skill/link の自動検査を [agent-docs CI](../../.github/workflows/agent-docs.yml)で実行する。文書・コードコメントの言語規則はレビューで確認する。

出典: [ライセンス](../licenses.md)、`AGENTS.md:20-29,58-69`。

## 主なリスク

| リスク | 影響 | 確認・軽減案 |
|---|---|---|
| 常時 ready の VM と BM scheduler | storage/BLE の遅延処理が進まない | foreground service の実行点を P1 で作る |
| native callback の長時間実行 | tick flag だけでは即時中断できない | callback を短くし、長い I/O は非同期化 |
| app RAM 237 KiB と参考 stack/heap | 単純流用で予算不足 | image ごとに map と high-water を測る |
| const bytecode の RAM 見積もり | 全体コピー不要でも IREP/String 等は消費 | map と pool 統計で確認 |
| VM ID だけの権限 | 再利用・子 task で漏れる可能性 | lifecycle に結び付けた認可試験 |
| 将来の OpenBlink 保存 | 電源断時の program 消失 | 採用時に保存・認証・fallback を再設計 |
| single-bank firmware 更新中断 | main app が起動不能 | 独立 loader の recovery を試験 |
| dummy key / BOOTCONF lock | 不正更新または開発復旧困難 | release gate と製造手順を分離 |
| vendor/online latest の差 | 手順・API の不一致 | 固定 SHA と版付き資料を優先 |

表の影響は設計上のリスク評価で、RBOS で発生を観測した障害ではありません。根拠となる実装・容量は上記の各調査文書に示しています。

[調査索引へ戻る](../README.md)
