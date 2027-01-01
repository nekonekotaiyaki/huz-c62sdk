#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: セーブとロードの見本を作る。build/samples/save.ex ができる
#
# 必要なもの:
#   huzcc      PATH にあること（配る形の huz/bin。ライブラリとヘッダーは、隣の huz/lib と huz/include から使われる）
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/samples/obj
cd build/samples/obj			# 途中の .o は、ここにできる
SRC=../../../samples/save

huzcc -O2 -W3 -o ../save.ex $SRC/main.c $SRC/save.c $SRC/saveui.c $SRC/menu.c $SRC/text.c $SRC/draw.c $SRC/scene.c $SRC/art.c \
	$SRC/pad.c $SRC/sound.c -lhuz -lfsys
echo "build/samples/save.ex"
