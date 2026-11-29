# RNG API

[調査資料一覧](../README.md)

`RNG.bytes(length)` は MPIG にない RBOS 拡張です。引数は整数の 0〜256 で、指定した長さのバイナリ String を返します。NUL も結果に含まれます。長さが0なら乱数源を呼ばず、空の String を返します。

引数の個数やキーワードの誤りは `ArgumentError`、整数以外は `TypeError`、範囲外は `RangeError` です。エントロピー不足を含む乱数 API の失敗は `RuntimeError` です。部分結果や代替の乱数は返しません。呼び出しは同期処理で、RBOS は自動再試行やタイムアウトを設けません。

## nRF54L15-DK の乱数源

固定版 NCS v3.3.0 / BM v2.0.1 の `psa_generate_random` を使います。出力は CRACEN の TRNG をシード源とする CTR_DRBG の乱数であり、TRNG の生データではありません。暗号用途向けの乱数源を使いますが、RBOS は独自の認証や乱数品質の評価をしていません。Wasm fake は決定的なテスト値を返すため、暗号用途には使えません。

SDK の PSA 初期化と CRACEN ドライバーは既存構成で有効です。pin や IRQ を追加で予約しないため opt-in にはしません。CRACEN 固有 API で別の状態を管理したり、S115 の `sd_rand_application_vector_get` の seed 状態に依存したりせず、既存の PSA 経路を使います。

Wasm はバイナリ値、入力の拒否、失敗後の再取得を検査します。BM のコンパイル・リンクは実機動作を保証しません。DK での連続取得、BLE 接続中の応答時間と watchdog への影響は未確認です。
