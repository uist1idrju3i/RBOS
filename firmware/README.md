# RBOS のファームウェア

[実装・検証状況](../research/implementation/status.md) / [固定 SDK でのビルド](../research/implementation/bm-build.md) / [DK の試験順と証拠](../research/implementation/checklist.md#残る-dk-試験の進め方)

## BLE の名前・広告・交渉（0.2.0）

この節は既定の BLE 構成を扱います。[Ruby BLE](../research/implementation/ble-api.md) を有効にする `ble.conf` は、BM preflight と firmware CI の独立した `ble` 構成で使います。通常の `debug` と `release` では有効にしません。

app の広告名は `RBOS_XXXX` です。`CONFIG_RBOS_BLE_NAME_PREFIX` の既定値は `RBOS`。FICR DEVICEID の word 1、word 0 の順に、各 word を big-endian の4 bytesにして連結します。固定 Zephyr の `hwinfo_get_device_id()` と同じ8 bytesを、OpenBlink と同じ reflected CRC16（多項式引数 `0x9EB2`、seed `0xFFFF`、最終 XOR なし）へ渡し、`%04X` の大文字16進4桁にします。CRC は BM の `crc16_reflect()` を使い、名前の生成と byte 順は host unittest で検査します。

4桁への縮約なので名前は一意ではなく、端末の認証にも使えません。prefix は1〜21 bytesです。Flags の3 bytesと名前 AD の header 2 bytesを含め、従来広告の31 bytesに収めます。空・長すぎる prefix は BLE 初期化で拒否します。`RBOS_XXXX` は9文字、C buffer は終端込みで最低10 bytesです。

広告は起動時に FAST（10秒、20 ms間隔）を開始し、その後は SLOW（40 ms間隔）を無期限に続けます。`CONFIG_BLE_ADV_SLOW_ADVERTISING_TIMEOUT=0` を SDK が duration に渡し、S115 の general discoverable mode では0が無期限を意味します。timeout による IDLE へは移らず、接続時は広告を終了し、切断後は既存の SDK 設定で FAST から再開します。広告エラーに対する独自の再試行は追加していません。

app は DLE TX/RX の上限を251 bytes、ATT MTU を247 bytesに設定します。相手からの要求には SDK が自動応答しますが、接続時に自分から交渉を開始しません。実効値は相手の対応にも依存します。loader は別 image で、その DLE/MTU 設定を変更しません。

広告名が変わる利用者向けの変更を、未公開の0.2.0に含めます。VERSION と TWEAK は据え置きます。BM evidence の前後比較は静的 RAM 配置の比較です。MTU による SoftDevice 内部の必要 RAM は実行時に確認するため、map の差分だけで余裕を保証しません。実機での名前・無期限広告・切断後再開・BLE 交渉・消費電力は未確認です。

## MCUmgr reset と loader（0.2.0）

app の BLE MCUmgr は OS group（0）の reset（5）の write だけを有効にします。echo、parameters、bootloader info、info、IMAGE、SETTINGS は無効です。reset は常に loader への遷移を要求し、通常起動や任意の boot mode を選ぶ API ではありません。GPREGRET1 の boot mode を `BOOT_MODE_TYPE_BOOTLOADER` に書いた後、SDK sample と同様に応答の `BLE_GATTS_EVT_HVN_TX_COMPLETE`、切断、warm reboot の順に処理します。通知前に相手が切断した場合は通知を待たずに reboot します。boot mode の書込み失敗や処理中の再要求はエラー応答です。

待機は C maintenance の state machine で行い、Ruby や supervisor を block しません。通知が来なければ切断まで待ち、切断 API が失敗したら maintenance で再試行します。切断要求が成功した後は実際の切断 event を待ちます。保守処理が完了する限り、既存の WDT feed を維持します。

Ver 1 の security は OPEN です。**他人に reboot される可能性があります。image の署名は loader が検証します。認証は将来の課題です。** app 自体に image upload はありません。loader の名前は `sysbuild/firmware_loader.conf` で `RBOS_DFU` に固定し、retention clipboard による名前の引継ぎは有効にしません。

MCUmgr の128-bit service UUID は SDK sample に倣い scan response だけに載せます。既定の名前 AD は11 B、Flags は3 B、UUID AD は18 Bで、同じ広告に入れると32 Bになり31 Bを超えます。scan response の UUID AD は18 Bで収まります。UUID の取得には active scan が必要です。

### SoftDevice RAM の包含による判断

固定 SDK の `samples/boot/mcuboot_recovery_entry` を同じ nRF54L15 S115/MCUboot board で build し、生成 `.config` と DT を app・loader と比較しました。MCUmgr 追加後の app も、全対象項目で sample と loader 以下です。以下は `nrf_sdh_ble.c` の `sd_ble_cfg_set()` に渡す全設定項目と、DLE の比較です。ゼロ初期化される未使用 field も同じです。

| 項目 | RBOS app（追加前→追加後） | SDK recovery sample / loader |
|---|---|---|
| connection tag | 99 → 99 | 99 |
| 接続数 | 1 → 1 | 1 |
| GAP event length | 3 → 3 | 10 |
| peripheral role / central role / central secure | 1 / 0 / 0 → 同じ | 1 / 0 / 0 |
| 広告セット数 | 1 → 1 | 1 |
| ATT MTU | 247 → 247 | 498 |
| vendor UUID 数 | 0 → 2 | 2 |
| GATT attribute table | 1408 B → 1408 B | 1408 B |
| Service Changed | 無効 → 無効 | 無効 |
| DLE TX / RX | 251 / 251 → 同じ | 251 / 251 |
| `sd_ble_cfg_set()` に渡す app RAM 開始位置 | `0x20004400` → 同じ | `0x20004400` |
| DT の SoftDevice 領域 | 17,280 B → 同じ | 17,280 B |

根拠は固定 SDK の `subsys/softdevice_handler/nrf_sdh_ble.c:155-237`、`boards/nordic/bm_nrf54l15dk/bm_nrf54l15dk_nrf54l15_cpuapp_s115_softdevice_mcuboot.dts:87-105` と各 build の生成物です。`s115_10.0.1_release-notes.rst:19-25` の4.1 kBは最小値で、設定別の上限や算出式ではありません。調査した S115 文書には、この構成の必要量を確定できる算出式・表は見つかりませんでした。

これは「出荷 sample が同じ配置で動く設定に包含される」という**推論であり、実機での確認ではありません。実機の RAM 使用量 log での確認は Phase B**です。app は起動時に `sd_ble_enable()` が返す必要開始位置と DT の開始位置を照合します。Phase B では `sd_ble_cfg_set()` の設定エラーがないこと、BLE 初期化の成功、必要開始位置が `0x20004400` 以下であることを確認します。MCUmgr 通知・切断・reboot・loader 起動・署名検証も実機では未確認です。

未公開の0.2.0への機能追加として、VERSION と TWEAK は変更しません。公開済みの版からの更新互換性を確認したという意味ではありません。

## WDT・fatal・reset reason（0.2.0）

`CONFIG_RBOS_WDT=y` と `CONFIG_RBOS_WDT_TIMEOUT_MS=2000` を既定とし、WDT30 を nrfx から直接使います。DT node や Zephyr watchdog device は不要です。`CONFIG_NRFX_WDT` は RBOS の設定から選択します。固定 S115 の予約定義には WDT30/31 の予約がなく、BM board も driver を有効にしています。MCUboot は両 instance の reload register へ feed しますが、選択される nrfx 経路の `MCUBOOT_WATCHDOG_SETUP()` は空で、WDT を起動しません。実機での引継ぎは未確認です。既に WDT30 が動いていた場合は再設定せず fatal とします。

初期化完了後、supervisor の開始時に WDT を起動します。CPU sleep 中は動作し、debugger の halt 中は停止します。feed は foreground の `rbos_maintenance()` が戻った後だけです。前回の feed（初回は起動）から timeout 以上経っていれば、戻ってきても feed を再開しません。tick IRQ・VM の復帰だけ・再入した poll は feed の根拠にしません。初期化中は監視対象外です。

release は `CONFIG_RBOS_FATAL_REBOOT=y` とし、fatal の冒頭で `CONFIG_RBOS_FATAL_FLUSH_MS=100` の single-shot BM timer を予約します。従来の Ruby 出力と log を flush した後に `sys_reboot(SYS_REBOOT_COLD)` を呼びます。BM UARTE の送信は同期式なので、単に flush の前後で時刻を見る方式は使いません。flush が戻らない場合も timer IRQ から同じ reboot API を呼び、timer の開始に失敗したら直ちに reboot します。IRQ が進まない故障では、この期限を保証できず、起動済みの WDT が最後の reset 手段になります。

debug・stress・oom の既定は `CONFIG_RBOS_FATAL_REBOOT=n` です。fatal 時だけ WDT を停止し、従来どおり log を出して halt します。debugger halt 時の pause とは別の処理です。debug の停止を維持するため WDT の stop 機能を許可しますが、通常動作中に停止する Ruby API はありません。LED と Task API は変更しません。

起動時は `nrf_reset_resetreas_get(NRF_RESET)` の生 bitmask を `reset reason=0x........` として log に出し、読んだ bit を `nrf_reset_resetreas_clear()` で clear します。SoftDevice を通す旧 reset reason API は使いません。これは bootloader 通過後に application が読めた値であり、実機での原因判別や clear の結果は未確認です。

### WDT fault 検査

四つの通常 profile は変えず、debug build の追加 conf として `firmware/wdt-fault.conf` を用意しました。通常の debug build コマンドに `-DEXTRA_CONF_FILE=<repo>/firmware/wdt-fault.conf` を渡すと、最初の native poll が maintenance の直前で止まり、IRQ と CPU sleep は継続しても feed しません。debug 最適化・WDT 有効・fatal halt の組合せだけで選択できます。四 profile 用の evidence gate は通常の feed 経路を必須とするため、この故障注入 image の収集には使いません。実機へ書き込む場合は reset を反復するため、検査後に fault を無効にして通常 image を書き戻してください。

host は feed の完了・期限・再入・起動失敗、WDT adapter、fatal の halt/reboot・flush 停滞・timer 失敗を検査します。Wasm は native 処理の停滞後に feed されないことを fake で検査します。四 profile の BM evidence には WDT 設定の ELF 絶対 symbol と `.config` の照合、WDT・supervisor・fatal・reset reason の関数、署名 image の byte hash を含めます。実機での timeout、reboot、reset reason、debugger halt、BLE と併用した周期は未確認です。

対象と build 手順は [BM build 手順](../research/implementation/bm-build.md)を参照してください。flash / erase は build に含めません。

P2 の `Temperature.read` は共有 binding と `src/platform/nrf/backend.c` で実装し、S115 の `sd_temp_get` を利用します。既定／stress profile の coordinator は P1 自己検査の後に `temperature c=<Floatの°C>` を一回出します。P1 の PASS/stats 形式は変えません。OOM profile では coordinator を実行しません。[API 契約・同期処理・未確認条件](../research/implementation/temperature-api.md)を参照してください。

P2 は GPIO と Button の [共有 API・DT pin メタデータ・GPIOTE 配送](../research/implementation/gpio-button-api.md)も実装します。既定の `RBOS_PERIPHERAL_EXERCISE` は自己検査の終了後に LED1 を GPIO API で点灯し、Button の物理値と count、温度と三電源の反復値を出します。通常は4つの Button を監視しますが、System OFF が有効な場合、復帰用の Button 1 は監視しません。この診断 task が Button を所有するため、製品 Ruby では task を置き換えるかこの設定を無効にしてください。console は UARTE20、pairing/bonding は非対応のままです。

LED0 は C の状態表示専用です。起動中と `mrbc_hal_abort()` の fatal 直前は点灯し、Ruby scheduler の開始直前に消灯します。点滅や WDT は追加しません。極性は `BOARD_LED_ACTIVE_STATE` に従います。正常時の消灯は heartbeat や実行継続の保証ではありません。

backend は `BOARD_PIN_LED_0` の物理 pin を予約し、GPIO の生成・設定・読出し・書込みと Button の取得を拒否します。`:led0`、Integer、String のどの形式でも `RuntimeError: Pin is reserved` となり、hardware access は行いません。LED1〜3 と既存の Button pin は引き続き使用できます。Wasm fake も board pin table の LED0 を予約します。実機の点灯・電気特性は未確認です。

## build 時の生成

先に `git submodule update --init --recursive --depth 1 vendor/mruby vendor/mrubyc` で Prism まで取得します。`cmake/mrubyc.cmake` は `vendor/mruby` を app の `mruby-host/<SHA>/` にコピーし、host の Ruby と C compiler で mruby 4.1.1 の `build/mrbc/bin/mrbc` を作ります。compiler binary は配布しません。

既存の host compiler を使う場合は、west build の `--` の後で `-DRBOS_MRBC=/absolute/path/to/mrbc` を指定します。Prism と RITE0400 の版表示が必要です。`mrbc --version` は mruby のリリース番号を表示しないため、固定版と同じ compiler が必要な場合は既定のビルドを使ってください。

mruby/c の `src/`、`support/`、`mrblib/` も build directory にコピーします。vendor にある `mrblib.c` は使わず、コピー上で `make -C mrblib MRBC=... all` を毎回 configure 時に実行します。vendor にない `_autogen*.h` は、コピー上の `make -C src autogen` で生成します。vendor のファイルは変更しません。元の VM source と mrblib の変更は CMake の再構成対象です。

既定 profile では、`coordinator`、`worker_a`、`worker_b`、診断が有効なら `peripherals` の順に user Ruby task を作ります。各 `.rb` は build 時に `mrbc -B` で `const uint8_t` 配列へ変換し、生成した `embedded.c` の表から task を作ります。`.rb` の変更は対応する配列の再生成対象です。bytecode は RRAM の rodata に置き、RAM へコピーしません。

生成した task 配列と mrblib は `tools/bm-build/check-bytecode.py` で検査します。先頭の `RITE0400` と、big-endian の宣言サイズが実サイズと一致することを確認し、不一致なら build を止めます。正常・空・不正 magic・不正 version・不正 size の検査は `tests/check-changes/test_bytecode.py` に置き、CI の変更判定 job でも実行します。

VM 数と pool は `CONFIG_RBOS_MAX_VM_COUNT`（既定 8）と `CONFIG_RBOS_VM_POOL_SIZE`（既定 65536 bytes）で設定します。VM の他の設定は上流の既定値です。release は `CONFIG_RBOS_VM_NDEBUG` により、mruby/c source だけに `NDEBUG` を追加します。

## 資源予約

S115 の DPPI/PPIB 予約を nrfx allocator へ渡す header を application Kconfig の先行 default で選択し、Zephyr/nrfx library にも include path を渡します。`src/resources.c` は最終選択の header と IRQ/GRTC の前提を検査し、BLE 初期化成功後に SD RAM・BM heap byte 数・event header サイズを記録します。予約と callback context、診断値の読み方、未確認の実機項目は [P2 の資源予約](../research/implementation/resource-reservations.md)を参照してください。

## 実行

BM の repeated timer は 31 ticks（992 µs）周期です。絶対 uptime から経過した整数 ms を求め、経過分だけ `mrbc_tick()` を呼びます。IRQ lock は BASEPRI により SoftDevice の priority 0/1 を残します。BLE のイベントは BM scheduler を通して main context で処理します。

0.2.0 では firmware 専用の `RBOSSystem.service` と system Ruby task を削除しました。全 task は user Ruby として生成し、Task API 自体は変更しません。mrblib・binding・task の初期化後に C supervisor を有効にします。`mrbc_vm_run` の link wrapper と HAL idle が期限を確認し、既定10 ms周期で最大1回の maintenance を実行します。再入時は実行せず、Ruby callback や method lookup は使いません。全 user task の終了後も C の poll/idle loop を続けます。

maintenance は BM scheduler、binding 後処理、最大4回の log processing、pool の使用量集計を実行します。統計 log は既定10000 ms周期です。pool の最大値は maintenance 時点の観測値で、呼出し間の一時的な最大割当ては含みません。LTO は wrap を迂回する可能性があるため build を拒否します。長い native callback と BM queue drain の遅延上限は保証しません。

tick の最小・最大間隔、catch-up 回数、`mrbc_tick()` 回数は、前回の統計から今回までの区間値です。出力用の snapshot と reset を一つの `irq_lock()` 内で実行し、出力中の tick は次の区間へ数えます。pool 最大値と idle / supervisor 回数は起動後の累積値です。`supervisor=` は wrapper 経由で実行した maintenance、`idle=` は HAL idle または全 task 終了後の C loop 経由で実行した maintenance の回数です。poll 自体や HAL idle の呼出し回数ではなく、両経路を合わせて周期制限します。stack は出力時点の paint scan による high-water の推定値で、厳密な最大深さではありません。

統計の末尾の `drain_us` は、区間内の `bm_scheduler_process()` 一回あたりの最大経過時間（µs）です。main context の保守経路で cycle counter を呼出し前後に読み、表示後に最大値を reset します。割り込みによる中断時間も含む観測値で、queue 処理時間の保証上限ではありません。ほかの統計 field の順序は変えません。

ISR stack は `CONFIG_INIT_STACKS` で paint します。main stack は no-thread path では自動 paint されないため、main の最初に現在の PSP より 256 bytes 下まで paint します。統計の main stack 使用量は、この未 paint の余裕も使用済みとして数える保守的な値です。

`ruby/selftest/` の三つの user task は firmware 専用 API を使いません。Wasm runner へ coordinator、worker_a、worker_b の順で渡せます。busy worker は timeslice の検査用で、通常の待機方法としては使いません。stress は二つの spinner を追加し、oom は `fault/oom.rb` 一つだけを実行します。VM は一つの共有実行環境で、独立 runtime を追加していません。

build と Wasm の成功だけでは、実機の tick 精度、stack の余裕、BLE 接続や切断後の再広告を確認できません。これらは実機での確認が必要です。

## DK 試験用 profile

Kconfig choice `RBOS_TEST_PROFILE` の既定は SELFTEST です。STRESS/OOM は debug build の west build の `--` の後に、それぞれ `-DEXTRA_CONF_FILE=<RBOS>/firmware/stress.conf` / `-DEXTRA_CONF_FILE=<RBOS>/firmware/oom.conf` を渡して選びます。全 profile が user task だけを生成します。CI は debug/release に加えて stress/oom/ble を build し、同じ `firmware-evidence-<variant>-<sha>` 形式で証拠を保存します。

STRESS は自己検査三 task に spinner 二 task を追加します。spinner は priority 128 で、coordinator の最終 PASS 後の `$p1_done` を sleep_ms で待ち、開始行を出して常時 ready の loop に入ります。各 spinner は VM tick で10000 msごとに `stress a=<count>` / `stress b=<count>` を出し、count は int32 の範囲に収めるため100万で巡回します。loop 内に sleep はありません。診断有効時は既定8 VMに対して計6 taskです。完全接続窓5分の条件は旧イメージで確認済みです。現行版での負荷試験は [実装・検証状況](../research/implementation/status.md)のとおり未確認です。

OOM は `fault/oom.rb` 一つだけを実行します。`OOM: start` の後、配列に1024 byte の文字列を保持し続けます。pool が枯渇すると HAL の `mrbc_hal_abort` が `RBOS fatal: Ruby pool exhausted` を記録します。NoMemoryError の rescue loop ではありません。旧 debug イメージで fatal log を確認しましたが、現行版の halt や release の再起動は未確認です。Wasm は runner の HAL で実行するため、ファームウェア固有の fatal 処理は確認しません。

BM evidence の `supervisor-link.json` は rrt0 の VM 呼出し relocation と、最終 ELF の `mrbc_run → __wrap_mrbc_vm_run → mrbc_vm_run` を記録します。GNU `--wrap` は link 時に参照を書き換えるため、link 前の obj の参照名は `mrbc_vm_run` のままです。最終呼出し先と両関数の byte hash を signed image と照合し、wrapper symbol の存在だけで合格にはしません。full ELF と秘密鍵は収集しません。host 試験では wrap なしの対照 link を拒否します。

Wasm では製品の `src/supervisor.c` と A2 の保存済み Ruby 入力・HAL を使い、常時 ready、空 task、例外、sleep、全 task 終了後、初期化中の無効状態と再入を検査します。tick は compiler instrumentation による模擬で、BM の実時間精度を示す試験ではありません。DK log checker は過去の capture を改変せずに `service=` も読み、report の counter 名を `supervisor` に統一します。旧 capture の `idle` 回数の意味は現在と異なるため、版をまたぐ rate 比較には使いません。
