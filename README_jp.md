# huz-c62sdk

[English](./README.md)

Software Development Kit for Huz on HuC62 chipset Emulation System

ゲームに入るもの（リンクするもの、ヘッダー、見本のゲーム）を置くリポジトリです。

ファンが作っている、非公式のプロジェクトです。元のハードウェアとソフトウェアの権利を持つ会社とは関係がなく、承認も支援も受けていません。会社名と製品名は、それぞれの持ち主のものです。元の ROM、SDK のバイナリ、マニュアルは、入っていません。

## リポジトリの一覧
| リポジトリ | 中身 | ライセンス |
|---|---|---|
| [huz-c62emu](https://github.com/nekonekotaiyaki/huz-c62emu) | エミュレータ `huz` | GPLv3 以降 |
| [huz-c62manip](https://github.com/nekonekotaiyaki/huz-c62manip) | 設定と起動をする、画面付きのアプリ | GPLv3 以降 |
| [huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env) | ROM、設定のひな形、全部を集める `make_huz.sh` | GPLv3 以降 |
| [huz-c62dev](https://github.com/nekonekotaiyaki/huz-c62dev) | 開発ツール（コンパイラー、アセンブラー、リンカー、デバッガー） | GPLv3 以降 |
| **huz-c62sdk** | ゲームに入れるライブラリ、ヘッダー、見本のゲーム | zlib |
| [huz-c62tool](https://github.com/nekonekotaiyaki/huz-c62tool) | 画像、音声、動画の変換と、CD のイメージ作り | GPLv3 以降 |

遊ぶときも、ゲームを作るときも、[huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env) から始めてください。`make_huz.sh` が、各リポジトリでできたものを集めて、そのまま使える `huz/` フォルダーを作ります。

## 内容
- `src/startup/` 起動コード（`startup.s`）とスタック（`stack.s`）
- `src/lib/` ドライバーのライブラリ（`huz.a`）
- `src/pio/`、`src/fsys/` ROM の BIOS を呼ぶライブラリ（`pio.a`、`fsys.a`）
- `include/huz/` ライブラリのヘッダー
- `samples/cat/` 見本のゲーム「猫と魚」
- `samples/c62/` 3D の見本のゲーム「C62」
- `samples/save/` セーブとロードの見本「猫のおさんぽ」
- `samples/movie/` CD から動画を流す見本。起動できる CD のイメージも作る
- `samples/book/` CD からメインメモリに読み込む見本「機関車の絵本」。読んでいる間も、画面は動く
- `samples/map/` huz-ace で作ったファイルを表示する見本「線路のある町」
- `samples/psg/` huz-mml で作った曲を鳴らす見本「PSG で鳴らす」
- `samples/bg/` KING の BG の見本帳。ラスター多重スクロール、回転と拡大、奥へ延びる地面、松明、水の中
- `samples/fight/` HuC6270 を2個使う、格闘ゲームの試作「スミロドン 対 モア」。大きな2頭の手前と奥を、技ごとに入れ替える
- `samples/x3d/` 拡張ライブラリ `huzx3d` の見本。3D のモアになって、草原を歩く
- `tools/build.sh` SDK を作る

## 作り方
```
bash tools/build.sh                   # build/lib/ に、_startup.o、_stack.o、huz.a、huzx3d.a、pio.a、fsys.a ができる
```
`huzas`、`huzcc`、`huzlib`（huz-c62dev）が PATH に要ります。ほかの場所なら、環境変数 `HUZAS`、`HUZCC`、`HUZLIB` で指定します。

## 起動コード
リンクするとき、`_startup.o` を入力の先頭に置きます（プログラムは、0x8000 から実行されるため）。

本家の SDK の `_startup.o`、`_stack.o` と同じ名前なので、`LINKFILE` のフォルダーを変えるだけで使えます。警告文と10秒の待ちがなく、
命令キャッシュを有効にしてから `main` を呼びます。違いの一覧は、`src/startup/startup.s` の冒頭にあります。

## ライブラリ
```
#include <huz/king.h>

huzcc game.c -lhuz
```

| ヘッダー | チップ | 名前の始まり |
|---|---|---|
| `huz/nt.h` | HuC6261（画面の合成とパレット） | `nt_` |
| `huz/sup.h` | HuC6270（スプライトとタイル） | `sup_` |
| `huz/king.h` | HuC6272（KRAM、BG、CD-ROM、データの転送） | `king_` |
| `huz/rainbow.h` | HuC6271（動画と自然画） | `rainbow_` |
| `huz/soundbox.h` | HuC6230（PSG、ADPCM） | `soundbox_` |
| `huz/aurora.h` | HuC6273（3D とスプライト） | `aurora_` |
| `huz/kport.h` | K-PORT（パッド、マウス、マルチタップ） | `kport_` |
| `huz/timer.h` | タイマー | `timer_` |
| `huz/irq.h` | 割り込み（CPU と、割り込みコントローラ） | `irq_` |
| `huz/cache.h` | CPU の命令キャッシュ | `cache_` |

`huz.a` に全部入っています。使ったものだけがリンクされるので、使わないものでゲームが大きくなることはありません。

### 考え方
最下層の、ドライバーに近いライブラリです。**チップが求める手順はライブラリが行い、意味を決めることはアプリが行います。**
- 手順: 番号を書いてから値を書く、空きを待つ、長さを入れる、など
- 意味: どの値を、どの並びで、いつ書くか

そのため、次のものはありません。使いやすくするラッパーは、アプリの仕事です。
- 初期化の関数。レジスタは、アプリが決める
- 書いた値の控えなど、中で持つ変数
- 値の範囲の検査

レジスタとビットの名前は、読んで分かる言葉にしました。マニュアルでの呼び名は、ヘッダーのコメントの `< >` にあります。

割り込みの中と外で同じチップを使うときは、間に入られないように、アプリで守ってください（番号と値の、2回に分けて書くため）。
外側を `irq_disable` と `irq_restore` で囲むのが、簡単です。

### ROM の BIOS を呼ぶライブラリ
```
huzcc game.c -lhuz -lpio -lfsys
```

| ヘッダー | ライブラリ | 中身 |
|---|---|---|
| `huz/pio.h` | `-lpio` | PIO。ホストの画面への文字の表示と、ホストのファイル |
| `huz/fsys.h` | `-lfsys` | バックアップメモリのファイル。使い方は、ヘッダーの冒頭にある |

関数の名前、引数の順、定数、構造体の並びは、本家のライブラリと同じです。どちらも、番号を入れて ROM を呼ぶだけです。

`fsys_*` のパスは `unsigned char *` です。文字列をそのまま渡すと、`huzcc` の警告を多くしたとき（`-W3`）に、型の警告が出ます。

## 拡張ライブラリ
```
huzcc game.c -lhuzx3d -lhuz
```

最下層のライブラリの上に載せる、使うかどうかを選べるライブラリです。こちらは、意味まで決めます。中で変数を持ち、初期化の関数もあります。

| ヘッダー | ライブラリ | 中身 |
|---|---|---|
| `huzx/huzx3d.h` | `-lhuzx3d` | HuC6273 で、モデルを動かして描く。材質、ボーン、アニメーションコントローラー、カメラ、光 |

```
huzx3dInit(sHeap, sizeof(sHeap));
material = huzx3dCreateMaterial(gPicture, gColors);
model = huzx3dCreateModel(gModel);
huzx3dSetMaterial(model, 0, material);
ctrl = huzx3dCreateAnimController(model);
huzx3dPlayAnimation(ctrl, gWalk, HUZX3D_LOOP, 0);
for (;;) {
	huzx3dAdvance(ctrl, 1);
	huzx3dAddRenderOrder(model);
	huzx3dRender();
	huzx3dPresent();
}
```

モデルと動きは、`.glb`（Blender などで作れます）を、huz-c62tool の `modelconv` で変換して作ります。材質の色は、huz-AME で作ります。
ひざなどの、2つ以上のボーンにまたがる三角形は、CPU が頂点を動かして、隙間なくつなぎます。計算は、HuC6273 が描いている間に進めます。
使い方はヘッダーの冒頭、動くものは `samples/x3d` にあります。

受け持つのは HuC6273 と、材質の色だけです。画面の重なりやほかのチップは、アプリが決めます。

## License

zlib License。全文は [`LICENSE`](./LICENSE) を参照してください。

SDL2 と同じライセンスです。作ったゲームは、有料でも無料でも、どんなライセンスでも配れます。ソースの公開も、ゲームへの表記も
要りません（書いてもらえると、うれしいです）。SDK のソースを配るときだけ、`LICENSE` を残し、直したところがあれば、直したと
分かるようにしてください。

エミュレータ、ROM、開発ツールは、別のリポジトリにあって、そちらは GPLv3 以降です。

(C)2026 Huz Project
