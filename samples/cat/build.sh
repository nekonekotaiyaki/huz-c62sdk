#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: 猫のゲームを作る。build/samples/cat_sup.ex ができる
#
# 必要なもの:
#   huzcc      PATH にあること（配る形の huz/bin。ライブラリとヘッダーは、隣の huz/lib と huz/include から使われる）
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/samples/obj
cd build/samples/obj			# 途中の .o は、ここにできる
SRC=../../../samples/cat

# build 名前 描くソース
build() {
	huzcc -O2 -W3 -o "../$1.ex" $SRC/game.c $SRC/pad.c $SRC/sound.c $SRC/art.c "$SRC/$2" -lhuz
	echo "build/samples/$1.ex"
}

build cat_sup draw_sup.c
build cat_aurora draw_aurora.c
