# 読み取り専用 NFC Type 2 タグ

[調査索引](../README.md) / [検証状況](status.md) / [BM のビルド手順](bm-build.md)

nRF54L15-DK を読み取り専用の NFC-A Type 2 タグにします。既定では無効です。アプリのビルド時に `EXTRA_CONF_FILE` へ `firmware/nfc.conf` を追加して有効にし、DK の NFC アンテナを接続します。書き込み、リーダーモード、複数レコードは提供しません。MPIG にない RBOS 拡張です。

## Ruby API

```ruby
NFC.start(uri: "https://example.com/")
# 読み取りを受け付ける間は、この task を終了しない。
NFC.stop

NFC.start(text: "Hello", lang: "en")
NFC.stop
```

- `start` は `uri:` 単独、または `text:` と `lang:` の組を受け付けます。位置引数や未知のキーワードは `ArgumentError`、String 以外は `TypeError` です。
- URI はスキーム付きの表示可能な ASCII に限ります。空白は受け付けません。URI の表記を変更せず、NDEF の URI 識別コード 0 で記録します。テキストには空でない UTF-8、言語タグには ASCII の英数字と区切りのハイフンを使います。言語タグの先頭は英字に限ります。書式エラーは `ArgumentError` です。
- NDEF 全体はレコードヘッダーを含めて最大 988 バイトです。URI は最大 980 バイト、テキストは最大 `980 - lang.bytesize` バイトです。言語タグは 1～63 バイトです。上限超過は `RangeError` です。
- 成功時はどちらも `nil` を返し、無効な構成では `NotImplementedError` になります。ドライバーの失敗は `RuntimeError` です。

## 所有権と読み取り中の変更

最初に `start` に成功した task がタグを所有します。動作中の `start` は同じ task からでも `RuntimeError: Device busy` で拒否し、読み取り中の NDEF を変更しません。Ruby の String を後から変更してもタグには反映されません。内容を変えるには所有 task が `stop` してから再び `start` します。停止は進行中の読み取りを中断することがあります。

他の task の `stop` も busy になります。すでに停止していれば `stop` は `nil` を返します。所有 task の終了を foreground service が観測すると停止します。停止が失敗した場合、内容と所有権を保持して再試行します。Ruby へのイベント通知と polling API はなく、IRQ から Ruby は実行しません。

## SDK・資源・ライセンス

固定 NCS v3.3.0 / BM v2.0.1 の `samples/nfc/record_text_t2t` と同じく、nrfxlib の Cortex-M33 向けプリビルド `libnfc_t2t.a` と BM の NFCT platform を使います。ライセンスは **LicenseRef-Nordic-5-Clause**（固定 nrfxlib の `LICENSE`）です。NFC 有効時の成果物の通知には、リンクしたライブラリを記録します。

DK の P1.02/P1.03 は既定の NFC アンテナ端子です。NFC 有効時は RBOS の GPIO に割り当てられません。BM のドライバーは NFCT と、不具合回避に使う TIMER24 を専有し、両方の割り込みを優先度 5 で扱います。これらの Zephyr ノードは BM のボード定義で削除されています。

S115 が有効になった後でタグを開始します。BM ドライバーは読み取り機の電界を検出すると S115 経由で HFCLK を要求し、電界を失うと解放します。タグが動作中の System OFF は busy で拒否します。

Wasm fake は NDEF のバイト列、失敗、所有権と task 終了を検査し、電界や読み取り機は再現しません。BM preflight は設定とライブラリのリンクを検査します。実機では、スマートフォンでの URI・テキスト読み取り、読取り途中の停止と再開、BLE 併用時の動作・消費電力を別途確認します。
