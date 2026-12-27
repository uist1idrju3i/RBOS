# 変更履歴

利用者に影響する変更を日本語で記録します。[Keep a Changelog 1.1.0](https://keepachangelog.com/en/1.1.0/) と [SemVer 2.0.0](https://semver.org/spec/v2.0.0.html)に従います。RBOS の増分と公開手順は [semver skill](.agents/skills/semver/SKILL.md)を参照してください。

## [Unreleased]

### Security

- 脆弱性の報告先を [GitHub の非公開窓口](https://github.com/uist1idrju3i/RBOS/security/advisories/new) に統一しました。

### Added

- `RNG.bytes(length)` で、CRACEN の TRNG を乱数源とする PSA の乱数を最大256バイト取得できます。実機動作は未確認です。
- `Clock.monotonic_ms` と `Clock.monotonic_us` で、GRTC の単調時刻を読み取れます。実機での精度は未確認です。
- DK の System OFF と Button 1 復帰を選べる `Power.system_off(wake: :button1)` を追加しました。既定では無効です。
- System OFF を有効にすると、Button 1（P1.09）は復帰専用になります。既存の Ruby コードでも `GPIO` や `Button` から指定すると `RuntimeError: Pin is reserved` になります。
- DT で登録した外部入力に `GPIO#irq`、`irq_poll`、`irq_close` を追加しました。CI のピンは DK の P1.11 です。実機は未確認です。
- `firmware/nfc.conf` を追加すると、DK を読み取り専用の NFC Type 2 タグとして使えます。`NFC.start` で URI またはテキストを設定し、`NFC.stop` で停止します。実機は未確認です。
- `firmware/ble.conf` を追加すると、Ruby から BLE 広告の名前と manufacturer data を設定し、独自の GATT characteristic の値を読み取り・通知用に公開できます。実機は未確認です。
- `firmware/i2c.conf` と DT overlay を追加すると、Ruby から 7-bit I2C を 100/400 kHz で使えます。既定のイメージはピンを割り当てません。実機は未確認です。
- `firmware/spi.conf` と DT overlay を追加すると、Ruby から SPI の送信・受信・全二重転送を行えます。CS は GPIO で操作します。既定のイメージはピンを割り当てません。実機は未確認です。

- `CONFIG_RBOS_UART=y` で、nRF54L15-DK の UARTE30 を Ruby の UART として使えます。P0.00/P0.01 のループバック手順を追加しました。実機の送受信は未確認です。
- `CONFIG_RBOS_STORAGE=y` で、nRF54L15-DK の専用 RRAM 領域に Ruby から設定値を保存できます。固定版 ZMS の補正により、セクター回収を挟んだ書き込みや削除でも元の記録長を使います。電源断の復旧と DFU 後の保持は実機未確認です。

- nRF54L15-DK の LED3（P1.14）を PWM で制御できるようにしました。初回は1出力のみで、同じ pin を PWM と GPIO で同時には使えません。実機の波形は未確認です。

- DK 試験のログ検査をまとめて実行し、試験ごとのソース commit、HEX とログの SHA-256、未実施を含む判定を一つの報告書に記録できるようにしました。

- DK の P2 ログ検査で、試験時に指定した基準電圧と許容区間を使って P1.12 の外部 ADC を検査できるようにしました。オプションを指定しない場合は、従来のログもそのまま検査できます。

- nRF54L15-DK の P1.12 を `ADC.new(44)`、`ADC.new("P1.12")`、`ADC.new(:adc_ext0)` のいずれかで読み出せるようにしました。`read_raw` は整数、`read_voltage` と `read` は V 単位の Float を返します。内部三電源と同じ SAADC を使うため、先行する測定がある間は後続を拒否します。外部入力の実機動作と精度は未確認です。

- app 更新・初期導入の配布 evidence に、map を根拠とする第三者 inventory と `THIRD_PARTY_NOTICES` を追加しました。MCUboot NOTICE、S115 の agreement・ARM attribution、picolibc と libgcc の本文を各 build 後に収集し、必須 license の欠落を検査します。Mbed TLS と Oberon の Mbed TLS 由来部分は Apache-2.0 を選択します。全 object の最終的な license 適合は未確認です。API と image version の契約は変わらず、VERSION は未公開の0.2.0のままです。

- 未公開の0.2.0に、app の BLE MCUmgr OS reset 専用入口を追加しました。boot mode 設定、応答通知、切断、warm reboot の順に C maintenance で進め、loader 名を `RBOS_DFU` に固定します。UUID は31 Bの制約から scan response に載せます。security は OPEN で、第三者にも reboot される可能性があります。image の署名は loader が検証し、command 認証は将来の課題です。SoftDevice RAM は SDK sample・loader の設定への包含による推論を根拠とし、実機の RAM 使用量 log での確認は Phase Bです。VERSION は0.2.0のままです。

### Changed

- ホスト用 `mrbc` を mruby 4.1.1 に更新しました。Prism を取得するため、既存の checkout では `git submodule update --init --recursive --depth 1 vendor/mruby` を実行してください。製品 VM は mruby/c 4.0.0 のままです。

- Wasm 検査の固定 emsdk を 7.0.0 から 7.0.5 に更新しました。この emsdk 更新は製品用の mrbc、ファームウェア、公開 API に影響しません。

- README と [実装・検証状況](research/implementation/status.md)で、利用できる API と、host/Wasm・BM build・実機で確認した範囲を区別しました。API と firmware の版は変更しません。

- 検証済みの `main` コミットへ正式版のタグを push すると、ファームウェア署名のワークフローが始まります。署名には `production` の承認が必要です。公開は管理者が行います。

- 未公開の0.2.0で app の BLE 名を固定の `RBOS` から DEVICEID 由来の `RBOS_XXXX` へ変更します。prefix は Kconfig、suffix は OpenBlink と同じ reflected CRC16 と大文字16進4桁です。一意性・認証の保証はありません。広告は FAST 10秒から無期限 SLOW へ移り、切断後の再開を維持します。app の DLE TX/RX を251、ATT MTU を247とし、相手の要求へ自動応答する一方、自分から交渉を始めません。loader は変更せず、VERSION は0.2.0のままです。実機の広告・交渉・消費電力は未確認です。

- 未公開の0.2.0に、WDT30 の2秒監視と reset reason の起動 log・clear を追加しました。foreground maintenance の完了時だけ feed し、停滞後には再開しません。release の fatal は100 ms の BM timer を使って log flush に期限を設け、cold reboot します。timer IRQ 自体が動かない場合は WDT が最後の reset 手段です。debug は fatal 時に WDT を停止して halt します。Kconfig で切り替え、debug 専用の WDT fault conf を追加しました。LED と Task API は変更せず、VERSION は既存の0.2.0のままです。実機 reset・reset reason は未確認です。

- 0.2.0で LED0 を C の状態表示専用に予約します。GPIO と Button からの取得・設定・読出し・書込みは pin の指定形式によらず `RuntimeError: Pin is reserved` となります。起動中と HAL の fatal 直前は点灯、scheduler 開始後の正常時は消灯とし、診断 Ruby は LED1 へ移しました。他の LED・Button pin、Task API、WDT は変更しません。実機の表示は未確認です。利用可能な pin が減る非互換 MINOR ですが、未公開の A3 PR 1 と同じ0.2.0に含め、VERSION は変更しません。

- 0.2.0 向けに、Ruby の system task を C supervisor へ置き換えました。VM quantum 復帰と idle から期限付きで maintenance を実行し、全 user task が終了しても C の管理を続けます。統計の `service=` は `supervisor=` へ改名し、`idle=` とともに実際の maintenance 実行回数を数えます。LTO を拒否し、BM evidence で wrapper の実呼出しを照合します。Task API・WDT は変更しません。実機動作は未確認です。

### Removed

- firmware 専用の `RBOSSystem.service`、system task の登録 API、`system.rb` を削除しました。利用者の承認により非推奨 MINOR の猶予を置かず削除する例外とし、0.1.4 から非互換 MINOR の0.2.0へ進めます。Ruby 側で管理処理を呼ぶ必要はなくなります。TWEAK は新しい X.Y.Z の0とし、署名 image は `0.2.0+0` です。

### Added

- mruby・mruby/c・sdk-nrf-bm を Dependabot の対象から外し、正式 release tag の固定確認と新版の検出を週1回行う CI を追加しました。新版は依存ごとの issue に通知し、gitlink は自動更新しません。yomiyasu は Dependabot に残します。

- P4/A1 の host/build 受け入れ記録に、PR #45〜#50、四 profile の CI 配置結果、Phase B の残件を対応付けました。Wasm 専用 RAM harness は空 Ruby に加えて製品 Button の const 配列を load し、子 IREP・symbol ID・実際の String literal の生成と変更を分類計測します。製品 API・vendor は変更せず、実機の受け入れ完了とは扱いません。

- bytecode manifest の全 symbol に ELF/map の FLASH 範囲・非 writable section・生成 byte 一致の配置 gate を追加しました。最小限の配置 report を BM evidence で検証し、Wasm 専用 harness で RAM の段階別内訳を出力します。製品 API と vendor は変更しません。

- Wasm 検査の固定 emsdk を 7.0.0 に更新しました。中間版の変更履歴を確認し、既存の全試験と bytecode の mutation 試験を再実行しています。製品 mrbc・firmware・public API は変更しません。

- 四 profile の bytecode manifest を BM evidence に追加しました。入力 Ruby、固定 mrbc の版・実体 hash・正規化した引数、生成 C と bytecode の hash・長さ、task 対応を記録し、収集後にも検証します。ADC/Button と vendor mrblib も対象です。製品 bytecode の生成オプション・API・firmware 版は変更しません。ELF/map の配置 gate は含みません。

- const bytecode の空 Ruby・String 変更時の不変・task 削除後の symbol/method 寿命、header 不正と VM ID 枯渇の拒否を Wasm で検査します。既存 OOM fault task の runtime 検査も追加しました。製品 API・bytecode 生成オプション・firmware 版は変更しません。RRAM 配置や実機の受け入れは未確認です。

- 開発時の BM preflight、公開 API と RBS・異常系・寿命試験の在庫検査、firmware 四構成の成果物 verifier を追加しました。source/SDK、image header、checksum、秘密鍵不在、IRQ vector、map と build log を CI で照合します。Wasm の完了待ちは条件と期限で判定し、必須 PASS の欠落を失敗にします。実装・host/Wasm・BM build・実機受け入れの状態を分離しました。Ruby API・board の契約と firmware 版は変更しません。

- 0.1.4 向けに物理値で統一した GPIO API と、Integer/String/DeviceTree node label・sw alias の pin 解決を追加しました。既定は DK の LED/Button 8 pinだけを許可し、console pin と Button 所有中の再設定を保護します。Button は `poll` / `wait` / `each_event` / `pressed?` / `close` を備え、GPIOTE IRQ から16件の固定 ring、foreground mailbox、呼出し task の順で配送します。RBS、Wasm の寿命・overflow・VM ID 再利用試験、nRF adapter の host 試験、自己検査後の Ruby 診断 task、BLE 起動前の BM queue 容量・復帰 probe を追加しました。console は利用者承認で UARTE20 を維持し、pairing/bonding は引き続き非対応です。実機の GPIO/IRQ・電圧/温度精度・BLE/tick・SD RAM/queue・stack/pool の受け入れは未完了で、P2 全体の完了を意味しません。

- 0.1.3 向けに三電源の factory `ADC.internal(:dvdd)`・`ADC.internal(:avdd)`・`ADC.internal(:vdd)` を追加しました。`read_voltage` と alias の `read` は Float の V、`read_raw` は signed sample を返します。測定中の後発呼出しは RuntimeError（busy）とし、完了待ちは呼出し task だけを待たせます。nrfx の非同期校正・測定・STOP 確認、固定 DMA buffer と native request の寿命管理、RBS、host/Wasm の異常系検査を追加しました。実機の精度・IRQ/DMA・BLE/tick・stack/pool は未確認で、外部 pin ADC や P2 全体の完了を意味しません。
- 0.1.1 向けに `Temperature.read` を追加しました。S115 公式の `sd_temp_get` からダイ温度を Float の °C で返します。引数ありは ArgumentError、取得失敗は RuntimeError、インスタンス生成は TypeError です。共有 binding・RBS・Wasm fake と自己検査後の温度診断を追加しました。SDK の約50 µsは同期処理の目安で、精度・実時間・BLE/tick・stack/pool の実機確認は未完了です。固定 mruby/c の Float 無効 build は未対応で、binding の拒否処理のみ host で検査します。P2 全体の完了を意味しません。
- S115 の DPPI/PPIB 予約を nrfx allocator へ反映し、SCHED・NVIC/GRTC の前提を build 時に検査します。SD RAM と BM scheduler の起動診断、生成 DTS と image 別の設定抜粋を CI 成果物へ追加しました。実機での資源競合と容量の照合は未完了で、周辺機器 API の追加や P2 完了を意味しません。
- P2 の共通基盤として、native callback の引数・型・Integer 範囲・backend 失敗の helper と、借用値・生成値の返却処理を追加しました。16件の固定長 event ring は newest drop と pin ごとの Button coalesce を行い、stats に pending・overflow・coalesced を出します。実機の Button producer と Ruby への通知は未接続で、GPIO・温度 API の追加や P2 完了を意味しません。
- 実装計画の P5 に、BLE のデバイス名へシリアル番号由来の識別子を含める項目を追加しました。FICR の DEVICEID をもとに生成する方式で、OpenBlink の実装を参考に新規実装します。実装は未着手です。
- 利用者の決定により、P1 の残る資源・進行・予約・SDH 項目は観測値で完了とし、厳密な上限と進行保証を P6、予約表と SD RAM/queue の照合を P2 へ移管しました。Mutex は Wasm 試験と採用規約で十分とし、DK fault 試験は行いません。公平性閾値は2倍を維持し、P5 の DLE/ATT MTU・DFU 速度の実機測定と、一時 overlay/CI image の比較手順を記録しました。
- DK の X/Y 比較で a/b 約1.006を確認し、利用者は周期の組合せに依存しない案 X を採用しました。VM quantum の既定を1 tick、service sleep を従来の10 msとし、比較専用 overlay と CI matrix は削除しました。host モデルは維持します。自己検査に同 priority worker の1秒間の進捗比2倍以内を追加しました。
- P1 closeout 向けに STRESS/OOM profile、常時 ready spinner、保持割当て fault task、四 variant の CI artifact、区間最大の `drain_us` を追加しました。利用者の決定で stress 条件を完全接続窓5分へ変更し、DK OOM/abort と X/Y 接続 stress を確認しました。新既定 image `ef8514585aa2` の DK 自己検査10項目と完全接続400.140059秒の stress も PASS し、承認済み closeout 条件に対して P1 完了と判定しました。最終 log と checker 出力全文を回帰 fixture として保存しました。
- BLE 応答修正後の DK log、checker 出力、CI image と production.hex の hash を記録しました。旧約40.1秒の切断周期は再観測されず、再接続と slow 広告の約180秒後停止も確認しました。前後比較から応答追加の効果と推定しますが、旧切断理由は未確定です。旧偏り log と X/Y log を fixture にし、現在は公平性2倍超を FAIL として検査します。
- 固定 mruby/c の Mutex owner 終了・ensure 解放・priority inversion・非 owner unlock の Wasm fault test と、pool 最小値の任意実行探索を追加しました。自己検査は Wasm 10 KiB で成功、9 KiB で OOM でした。Mutex 利用規約と P2/P3/P5/P6 の担当・検証条件は承認済みの方針として記録し、未実装の項目を区別しました。
- DK console log の自己検査・stress・OOM checker と、macOS の時間制限付き capture 手順を追加しました。BLE 境界を除いた統計、spinner、試験時間を判定します。capture は Linux PTY で検査し、macOS 実機では未確認です。
- P1 の CI debug image による利用者の DK 自己検査、BLE 接続・切断後の再広告、区間 tick 統計と stack/pool 観測値を記録しました。範囲 erase の通常更新と、未確認の ERASE_NONE・release 実機等を区別しています。
- BM firmware に mruby/c scheduler、BLE 広告、system task による保守処理と統計出力を追加しました。Ruby は build 時に vendor の mruby から作った mrbc で組み込み、P1 の scheduler self-test を実行します。
- nRF54L15 DK の S115・MCUboot 向けに、版 0.1.0 の最小 firmware を追加しました。UARTE に版を表示し、LED0 を点灯します。
- debug は SDK の開発用署名鍵を使い、release はリポジトリ外の署名鍵を必須とします。
- release の build は、MCUboot の既定鍵と公開鍵が同じ鍵を、ファイル名を変えていても拒否します。
- firmware の debug/release build を検査する CI と、Environment `release` の Secret で署名する手動 release workflow を追加しました。

### Fixed

- GPIO の IRQ を購読したタスクを終了してすぐに再起動しても、同じピンを再び購読できます。古い購読の解除に失敗した場合は、解除に成功するまでピンを予約し、保守処理や次の購読時に解除を再試行します。
- nRF54L15-DK の GPIO IRQ は、エッジの間隔をマイクロ秒で比較し、デバウンスの指定時間より早いエッジを除外します。

- nRF54L15 secure application の GPIOTE interrupt group に合わせ、Button の GPIOTE20/30 handler を IRQ219/269 へ接続するように修正しました。従来は IRQ218/268 へ接続し、Button 押下時に unhandled IRQ fatal と reboot になりました。API と VERSION は変更しません。修正後の実機で SW0〜SW3 の押下と解放を確認しました。

- firmware で picolibc の浮動小数点 printf を有効にし、実機で Temperature.read と ADC.read_voltage の文字列表示が *float*.0 になる原因を取り除きました。API と VERSION は変更しません。修正後の実機で温度と三電源の数値表示を確認しました。

- 正式 release の通知 issue を close した場合、同じ候補版では再開しないようにしました。本文に記録した版より新しい正式版が出たときだけ再開します。

- 外部 mrbc の実体を同じ版の別 binary に差し替えたときも mrblib の生成記録を更新し、他の bytecode との compiler hash 不一致を防ぐようにしました。

- bytecode bundle の出力先を生成時に作り直し、同じ build directory で profile を切り替えたときに古い task のファイルが残る問題を修正しました。

- bytecode manifest の task 在庫を CMake の生成対象から記録するようにし、周辺機器の診断 task を無効にした build の失敗を修正しました。

- 0.1.2 向けに `Temperature.read` の keyword 引数の見落としを修正しました。位置引数とは別に検査し、取得前に ArgumentError とします。空の `**{}` は引数なしとして扱います。Wasm と Float 無効 guard の host 検査を追加し、宣言済みの「引数なし」契約に実装を合わせました。実機での温度検証は未完了です。
- BLE の PHY・data length・ATT MTU 要求に SDK の connection-parameters library で応答し、未保存の system attributes を初期化します。切断 reason と手順の要求・結果を低頻度で記録し、pairing は非対応として応答します。修正後の DK では400秒超の接続中に切断なしを確認しました。
- stress checker の既定条件を spinner 負荷中の完全接続 stats 窓300秒にし、100万で巡回する counter の差分 rate、a/b 比と2倍超の偏りの FAIL を追加しました。利用者の stress/OOM capture を fixture と実機証拠に記録しました。vendor scheduler は変更していません。
- DK log checker は行中の boot marker も認識し、最後の boot だけを判定するようにしました。reset 前の旧 stats や時刻を混ぜず、除外行数と選択を NOTE で知らせます。実 OOM capture を回帰 fixture に追加しました。
- actionlint 設定に `ubuntu-26.04` を登録し、未知 runner の診断を ignore せず検査できるようにしました。P1 の CI 成功記録と build 容量の履歴も更新しました。
- P1 の tick 統計を区間ごとにリセットし、区間内の mruby/c tick 回数を表示するようにしました。生成 bytecode の形式検査と、P1 self-test・VM source の依存関係を CI に追加しました。
- CI artifact の保存が実装済みだった P0・P6 のチェックリストと振り返りを訂正しました。通常 CI の7日間の保存と、正式 release の証拠の長期保管を区別しました。
- nRF54L15-DK の準備手順に、利用者報告の初回 KMU 準備、通常更新、LED・console・loader 入口の実機結果を記録しました。BM workspace 内での build、macOS の VCOM 設定、正しい期待 log を追記しました。erase なしの初回準備と DFU 後の新 image 起動は未確認です。試験用 v0.1.1 は未 commit の写しで、公開版の追加ではありません。

[Unreleased]: https://github.com/uist1idrju3i/RBOS/commits/main/
