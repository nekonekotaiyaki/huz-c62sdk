#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: huz-ace で作ったファイルを表示する見本を作る。build/samples/map.ex ができる
#
# 必要なもの:
#   huzcc      PATH にあること（配る形の huz/bin。ライブラリとヘッダーは、隣の huz/lib と huz/include から使われる）
#   od、sed    ファイルを、C の配列に直す（MSYS2 には、初めからある）
#
# 使い方: bash samples/map/build.sh
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/samples/obj_map
cd build/samples/obj_map		# 途中の .o と、data.c は、ここにできる
SRC=../../../samples/map

# array 配列の名前 ファイル
# ファイルの中身を、16bit ずつ、そのまま配列にする
array() {
	echo "const unsigned short $1[] = {"
	od -An -v -tu2 $SRC/$2 | sed 's/  *\([0-9][0-9]*\)/\1,/g'
	echo "};"
}
{
	array gTownScg town.scg
	array gTownMap town.tmap
	array gTownClut town.clpk
	array gLocoSsg loco.ssg
	array gLocoFrm loco.frm
	array gLocoAnm loco.anm
	array gKidSsg kid.ssg
	array gKidFrm kid.frm
	array gKidAnm kid.anm
	array gTextKcg text.kcg
	array gTextMap text.tmap
} > data.c

huzcc -O2 -W3 -o ../map.ex $SRC/main.c $SRC/anime.c $SRC/file.c $SRC/pad.c $SRC/sprite.c data.c -lhuz
echo "build/samples/map.ex"
