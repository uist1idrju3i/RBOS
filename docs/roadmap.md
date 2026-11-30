---
layout: page
title: ロードマップ
---
{% include nav.html %}

## 段階的な実装

期限を約束する release 計画ではありません。各段階で試験と制約を確認し、受け入れ条件を満たしてから次へ進む方針です。

| 段階 | 目標 | 主な確認点 |
|---|---|---|
| P0: build 基盤 | NCS Bare Metal の workspace と RBOS build 構成 | clean build、console、loader 入口、署名設定 |
| P1: OS の中核 | mruby/c HAL と BM イベント処理の接続 | 複数 task、idle、tick、SoftDevice と IRQ の共存 |
| P2: Ruby API | native class と共通の値・エラー規約 | 引数、所有権、backend の失敗、実機 peripheral |
| P3: C による管理 | C supervisor が user Ruby と独立して保守を実行 | LED0 の予約、watchdog、障害後の復旧 |
| P4: bytecode 結合 | const bytecode を firmware に埋め込む | RRAM 配置、alignment、RAM 予算、失敗時の安全状態 |
| P5: firmware 更新 | single-bank DFU の結合 | 署名、再 DFU、切断・電源断、製造と復旧の手順 |
| P6: 品質 | CI、長時間試験、公開に必要な情報 | 実機試験との役割分担、ログ、license notice |

## すでにあるものと、これからのもの

P0・P1 は承認済みの条件で完了しました。GPIO/Button、温度、内部三電源 ADC を実装し、debug image で Button の押下・解放と温度・電圧の数値表示を確認しました。Wasm と nRF firmware の build は CI で検査します。精度、実機の長時間試験、DFU の障害試験は残っています。

現在は Ruby bytecode をファームウェアに埋め込みます。製品設定を内蔵 RRAM に保存する機能は追加設定で使えますが、OpenBlink の BLE bytecode 転送、bytecode を個別に保存する仕組み、動的 reload、転送時の認証は未実装です。

## 参加するときの資料

- [段階計画と受け入れ条件](https://github.com/uist1idrju3i/RBOS/blob/main/research/implementation/porting-plan.md)
- [実装・検証状況](https://github.com/uist1idrju3i/RBOS/blob/main/research/implementation/status.md)
- [受け入れチェックリスト](https://github.com/uist1idrju3i/RBOS/blob/main/research/implementation/checklist.md)
- [採用・不採用の判断](https://github.com/uist1idrju3i/RBOS/blob/main/research/architecture/decisions.md)
- [将来の OpenBlink 対応](https://github.com/uist1idrju3i/RBOS/blob/main/research/openblink/future-support.md)
- [開発・参加]({{ '/development.html' | relative_url }})
