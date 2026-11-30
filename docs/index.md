---
layout: page
title: RBOS — Ruby Bytecode OS
---
{% include nav.html %}

## Ruby を主役にする組み込み OS

RBOS（Ruby Bytecode OS）は、mruby/c の VM と rrt0 scheduler を OS の中核に置くプロジェクトです。Nordic の nRF Connect SDK Bare Metal 上で、複数の Ruby task を動かす構成を研究しています。

製品開発者が主に Ruby を書き、通常は C を編集せずに使えることを目指しています。接続する機器に応じて、DeviceTree などでボードを設定します。

## 現在の状況

nRF54L15-DK 向けのファームウェアで Ruby task を実行できます。Ruby から GPIO、ADC、PWM を使えます。UART、I2C、SPI、NFC には追加設定が必要です。[対応範囲](https://github.com/uist1idrju3i/RBOS/blob/main/research/hardware/nrf54l15-dk-capabilities.md)では、未実装の機能も区別しています。

一部の機能は旧イメージで実機動作を確認しました。製品への導入に必要な試験は残っています。[実装・検証状況](https://github.com/uist1idrju3i/RBOS/blob/main/research/implementation/status.md)では、実機で観測した範囲を CI の検査と分けて示しています。

## 対象ハードウェア

対象は **Nordic Semiconductor nRF54L15-DK** です。central は使わず、SoftDevice は **S115** を使います。ビルド対象は次のとおりです。

```text
bm_nrf54l15dk/nrf54l15/cpuapp/s115_softdevice/mcuboot
```

初期構成では Ruby bytecode を build 時に firmware へ結合し、firmware の single-bank DFU で更新する方針です。OpenBlink 対応は将来計画です。

## 詳しく知る

- [構成とタスクモデル]({{ '/architecture.html' | relative_url }})
- [ロードマップ]({{ '/roadmap.html' | relative_url }})
- [開発・参加]({{ '/development.html' | relative_url }})
- [GitHub リポジトリ](https://github.com/uist1idrju3i/RBOS)
- [README](https://github.com/uist1idrju3i/RBOS/blob/main/README.md)
- [調査索引・判断記録](https://github.com/uist1idrju3i/RBOS/blob/main/research/README.md)
