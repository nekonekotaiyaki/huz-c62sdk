# PSG で鳴らす

[huz-mml](https://github.com/nekonekotaiyaki/huz-MML) で作った曲を、ゲームから鳴らす見本です。ドライバは `psg.c` と `psg.h` の2つだけで、ほかのアプリにも、そのまま持っていけます。

## 遊び方
- 左右: 曲を選ぶ
- I: 再生と停止
- SELECT: 終わる

## 作り方
配る形の `huz/bin` に PATH を通してから、次のようにします。
```
bash samples/psg/build.sh        # build/samples/psg.ex ができる
```

## 曲を変える
1. `minuet.mml` を huz-mml で「開く」。新しく作ってもよい
2. 「ゲーム用に書く」で、`song.psg` ができる
3. `minuet.psg` と入れ替えて、もう一度 `build.sh` を動かす

曲の名前は、`main.c` の `sSongs` にあります。

## 自分のアプリで使う
```
irq_enable();
psgInit();
psgPlay(gMinuet);		// .psg の中身
```
曲は、タイマーの割り込みで進みます。始めたら、毎フレームすることはありません。終わるときは `psgExit()` です。

- **タイマーと、PSG の6チャンネルを全部使います。** タイマーを別のことに使うアプリでは、`OnTimer` の中身を、そちらから呼ぶ形に直してください。
- 割り込みの中で `SOUNDBOX_PSG_CHANNEL` を選び直します。曲の途中で、ほかのところから PSG に書くときは、`irq_disable` と `irq_restore` で囲んでください。
- ADPCM は、一緒に使えます。CD の音楽（CDDA）は、PSG とは一緒に使えません。

## 見どころ
- ドライバは、計算をほとんどしません。周波数もタイマーの値も、huz-mml が計算してファイルに入れています。割り込みでするのは、数を1つ減らして、0 になったら続きを読んで、レジスタに書くことだけです。
- 割り込みの回数は、曲ごとに違います。huz-mml が、曲の中の全部の時刻を割り切れる、一番長い間隔を選びます。メヌエットは1秒に約 35 回で、画面の書き換え（60 回）より少なくて済みます。
- データは、メヌエット1曲で約 1.4KB です。

ファイルの形は、[huz-mml の README](https://github.com/nekonekotaiyaki/huz-MML/blob/develop/README_jp.md) にあります。

## ソース
| ファイル | 中身 |
|---|---|
| `psg.c` | ドライバ |
| `main.c` | 曲を選ぶところと、鳴っている音を画面に出すところ |
| `minuet.mml`、`tones.mml` | 曲の元。huz-mml で開ける |
| `minuet.psg`、`tones.psg` | 「ゲーム用に書く」で作ったもの |
| `screen.c`、`text.c`、`pad.c` | 画面、字、パッドのラッパー |
| `build.sh` | `.psg` を C の配列に直して、コンパイルする |

## License
zlib License（SDK と同じ）。曲のデータも含みます。「メヌエット」は C. ペツォールトの作品で、著作権は切れています。
