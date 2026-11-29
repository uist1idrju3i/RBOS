# 製品設定の保存

[実装前調査](../README.md) › 製品設定の保存

`firmware/storage.conf` を追加設定として読み込むと、nRF54L15-DK の S115 + MCUboot 向けに `Storage` が有効になります。既定は無効です。無効な構成で正しい形の呼び出しを行うと `NotImplementedError` を送出します。追加のピンや初期 bytecode は使いません。

## Ruby API

```ruby
sleep_ms(1) until Storage.ready?
Storage[0] = "ja"
sleep_ms(1) until Storage.ready?
puts Storage[0]
Storage.delete(0)
sleep_ms(1) until Storage.ready?
```

- キーは整数の 0〜7 です。値は最大 24 byte の `String` で、空文字列や NUL を含む任意のバイト列を保存できます。保存していないキーは `nil` を返します。
- 代入式の値は右辺です。削除は `nil` を返します。どちらも要求の受理を示し、永続化は保証しません。未登録キーの削除も可能です。
- `ready?` はマウント中・変更処理中は `false`、完了後は `true` です。処理中に取得・代入・削除を試みると、待たずに `RuntimeError: Device busy` を送出します。別の task も同じ保存領域を使うので、複数の task が更新する場合は利用側で調整してください。受理済みの要求は task 終了後も取り消しません。
- マウント・変更の失敗は `RuntimeError: Driver failure` になります。以後の操作を止め、再起動時に再マウントします。読み取り時に検出した値の破損は該当の呼び出しだけを失敗させます。自動で全消去しません。

## 記録と領域

ZMS の ID には Ruby の整数キーをそのまま使います。バージョン 1 の記録は識別子 `0x01` に続けて値のバイト列を格納します。空文字列も識別子を持つ1 byte の記録なので、ZMS の削除とは区別できます。別形式や長すぎる記録は読み出しを拒否します。ZMS の ATE CRC と、ATE に収まらないデータの CRC を有効にしています。

製品領域は RRAM の `[0x009c00, 0x00a000)` です。SoftDevice backend の消去単位（4 byte）と wear unit（16 byte）に合わせ、512 byte の論理セクターを2つ使います。最大長の記録は 16 byte の ATE と最大 32 byte のデータ領域を使います。8件で384 byte、ZMS の管理領域を含めても512 byte に収まります。もう一方のセクターは回収に使います。

boot、peer manager と retention fixture の `storage0`、MCUboot の両スロット、SoftDevice と metadata は変更しません。境界の非重複は有効時の build で検査します。retention fixture は製品機能と別の試験構成であり、同時には有効にできません。SRAM の retention clipboard とも別です。

## 中断からの復旧と DFU

再起動時の ZMS マウントは既存のセクターと ATE を検査し、中断して無効になった ATE は読み出しの対象にしません。書き込み中断時には旧値が残るか、新値の記録が完了している場合は新値を読めます。記録を再現できない破損からの復元は保証しません。読み取りエラー時に古い値を暗黙に返さず、ZMS がマウントできない場合も自動消去しません。

MCUboot の通常更新では対象スロットと製品領域が重ならないため、同じ配置と記録形式の firmware への DFU 後も残る設計です。全消去を伴う書き込み、領域や形式の変更は対象外です。

Wasm fake は変更完了前の中断、確定済みデータの再利用、形式破損、変更の失敗を検査します。ZMS 自体の動作を再現するものではありません。実機ではセクター回収中の電源断、CRC 不一致、通常 DFU 後の保持を確認する必要があります。

固定版 BM ZMS は回収時のデータコピーで、保留中の書き込み長を上書きします。RBOS は製品 storage のビルド時に SDK の写しへ修正を当て、保留中のポインターと長さを両方復元します。SDK のファイルは変更しません。preflight はこの補正済みのソースを compile/link します。回収中の可変長書き込みと削除は、実機で確認する必要があります。
