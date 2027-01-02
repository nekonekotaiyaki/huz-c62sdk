# x3d

拡張ライブラリ `huzx3d` の見本です。3D のモアになって、草原を歩きます。HuC6273 だけで描いています。

## 操作
- 左右: 向きを変える
- 上: 歩く。I も一緒に押すと、走る
- II: 地面をつつく
- III: 葉をくわえる、放す
- RUN: やめる

ほかの2羽は、気ままに動きます。

## 作り方
配る形の `huz/bin` に PATH を通してから、次のようにします。
```
bash samples/x3d/build.sh        # build/samples/x3d.ex ができる
```

## ソース
| ファイル | 中身 |
|---|---|
| `main.c` | 画面、材質、カメラ、1枚の流れ |
| `bird.c` | モア1羽。動き方と、見せる動きの切り替え |
| `pad.c` | パッドのラッパー |
| `tick.c` | タイマーの割り込みで数える時計 |
| `art/` | モデルと動きと色 |

## 見どころ
- **動きの移り変わり**: `huzx3dPlayAnimation` に、移る時間を渡すだけです。歩きから走りへ、なめらかに変わります（`bird.c` の `SetState`）。
- **物を持たせる**: `huzx3dGetBoneMatrix` で頭の向きと位置をもらって、葉をそこに置きます（`main.c` の `SetLeaf`）。
- **同じ形を何羽も**: 同じファイルから作ったモデルは、形を1つだけ置いて、一緒に使います。
- **待たない**: HuC6273 が描いている間に、CPU が次の姿勢を計算します。`huzx3dPresent` は待たずに戻ります。

## データの作り方
```
modelconv moa.glb                # moa.amdl と、moa_walk.amot など
modelconv leaf.glb
modelconv ground.glb
```
`modelconv` は、[huz-c62tool](https://github.com/nekonekotaiyaki/huz-c62tool) にあります。`.glb` は、Blender で開けます。

色は [huz-AME](https://github.com/nekonekotaiyaki/huz-AME) で `moa.ame` を開いて、「ゲーム用に書く」から `.clpk` にします。材質の番号が、`huzx3dCreateColorMaterial` に渡す色の番号です。
