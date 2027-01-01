#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: huz-mml で作った曲を鳴らす見本を作る。build/samples/psg.ex ができる
#
# 必要なもの:
#   huzcc      PATH にあること（配る形の huz/bin。ライブラリとヘッダーは、隣の huz/lib と huz/include から使われる）
#   od、sed    ファイルを、C の配列に直す（MSYS2 には、初めからある）
#
# 使い方: bash samples/psg/build.sh
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/samples/obj_psg
cd build/samples/obj_psg		# 途中の .o と、data.c は、ここにできる
SRC=../../../samples/psg

# array 配列の名前 ファイル
# ファイルの中身を、そのまま配列にする
array() {
	echo "const unsigned char $1[] = {"
	od -An -v -tu1 $SRC/$2 | sed 's/  *\([0-9][0-9]*\)/\1,/g'
	echo "};"
}
{
	array gMinuet minuet.psg
	array gTones tones.psg
} > data.c

huzcc -O2 -W3 -o ../psg.ex $SRC/main.c $SRC/psg.c $SRC/pad.c $SRC/screen.c $SRC/text.c data.c -lhuz
echo "build/samples/psg.ex"
