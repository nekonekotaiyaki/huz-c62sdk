#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: 拡張ライブラリ huzx3d の見本を作る。build/samples/x3d.ex ができる
#
# 必要なもの:
#   huzcc      PATH にあること（配る形の huz/bin。ライブラリとヘッダーは、隣の huz/lib と huz/include から使われる）
#   od、sed    ファイルを、C の配列に直す（MSYS2 には、初めからある）
#
# 使い方: bash samples/x3d/build.sh
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/samples/obj_x3d
cd build/samples/obj_x3d		# 途中の .o と、data.c は、ここにできる
SRC=../../../samples/x3d

# array 配列の名前 ファイル
# ファイルの中身を、そのまま配列にする。4バイトの境目に置かれるように、前に int を置く
array() {
	echo "const int ${1}_align = 0;"
	echo "const unsigned short $1[] = {"
	od -An -v -tu2 $SRC/art/$2 | sed 's/  *\([0-9][0-9]*\)/\1,/g'
	echo "};"
}
{
	array gGroundAmdl ground.amdl
	array gLeafAmdl leaf.amdl
	array gMoaAmdl moa.amdl
	array gMoaStand moa_stand.amot
	array gMoaWalk moa_walk.amot
	array gMoaRun moa_run.amot
	array gMoaPeck moa_peck.amot
	array gMoaClpk moa.clpk
} > data.c

huzcc -O2 -W3 -o ../x3d.ex $SRC/*.c data.c -lhuzx3d -lhuz
echo "build/samples/x3d.ex"
