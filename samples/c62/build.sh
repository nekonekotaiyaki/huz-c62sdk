#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: C62 を作る。build/samples/c62.ex ができる
#
# 必要なもの:
#   huzcc      PATH にあること（配る形の huz/bin。ライブラリとヘッダーは、隣の huz/lib と huz/include から使われる）
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/samples/obj_c62
cd build/samples/obj_c62		# 途中の .o は、ここにできる
SRC=../../../samples/c62

huzcc -O2 -W3 -o ../c62.ex $SRC/main.c $SRC/world.c $SRC/loco.c $SRC/smoke.c $SRC/view.c $SRC/model.c $SRC/sprite.c $SRC/font.c \
	$SRC/math3d.c $SRC/pad.c $SRC/sound.c $SRC/tick.c -lhuz
echo "build/samples/c62.ex"
