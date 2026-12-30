# huz-c62sdk

Software Development Kit for Huz on HuC62 chipsets Emulation System

ゲームに入るもの（リンクするもの、ヘッダー、見本のゲーム）を置くリポジトリです。

## 内容
- `src/startup/` 起動コード（`startup.s`）とスタック（`stack.s`）
- `tools/build.sh` SDK を作る

## 作り方
```
bash tools/build.sh                   # build/lib/ に、_startup.o と _stack.o ができる
```
`huzas`（huz-c62dev）が PATH に要ります。ほかの場所なら、環境変数 `HUZAS` で指定します。

## 起動コード
リンクするとき、`_startup.o` を入力の先頭に置きます（プログラムは、0x8000 から実行されるため）。

本家の SDK の `_startup.o`、`_stack.o` と同じ名前なので、`LINKFILE` のフォルダーを変えるだけで使えます。警告文と10秒の待ちがなく、
命令キャッシュを有効にしてから `main` を呼びます。違いの一覧は、`src/startup/startup.s` の冒頭にあります。

## 予定
1. ライブラリとヘッダー
2. 見本のゲーム

## License

zlib License。全文は [`LICENSE`](./LICENSE) を参照してください。

SDL2 と同じライセンスです。作ったゲームは、有料でも無料でも、どんなライセンスでも配れます。ソースの公開も、ゲームへの表記も
要りません（書いてもらえると、うれしいです）。SDK のソースを配るときだけ、`LICENSE` を残し、直したところがあれば、直したと
分かるようにしてください。

エミュレータ、ROM、開発ツールは、別のリポジトリにあって、そちらは GPLv3 です。

(C)2026 Huz Project
