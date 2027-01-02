#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: 「スミロドン 対 モア」を作る。build/samples/fight.ex ができる
#
# 必要なもの:
#   huzcc      PATH にあること（配る形の huz/bin。ライブラリとヘッダーは、隣の huz/lib と huz/include から使われる）
#   od、sed    ファイルを、C の配列に直す（MSYS2 には、初めからある）
#   samples/psg/   音を鳴らすドライバ（psg.c）と、効果音を借りる
#
# 使い方: bash samples/fight/build.sh
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/samples/obj_fight
cd build/samples/obj_fight		# 途中の .o と、data.c は、ここにできる
SRC=../../../samples/fight
PSG=../../../samples/psg

# array 配列の名前 ファイル
# ファイルの中身を、16bit ずつ、そのまま配列にする
array() {
	echo "const unsigned short $1[] = {"
	od -An -v -tu2 $SRC/art/$2 | sed 's/  *\([0-9][0-9]*\)/\1,/g'
	echo "};"
}
# sound 配列の名前 ファイル
# 効果音を、1バイトずつ、そのまま配列にする
sound() {
	echo "const unsigned char $1[] = {"
	od -An -v -tu1 $PSG/se/$2 | sed 's/  *\([0-9][0-9]*\)/\1,/g'
	echo "};"
}
# poses 配列の名前 ファイルの名前 枚数
# 名前1.ssg、名前2.ssg …… を、1つの並びにまとめる
poses() {
	local i table=""
	for i in $(seq 1 $3); do
		array $1$i $2$i.ssg
		table="$table $1$i,"
	done
	echo "const unsigned short *const $1[] = {$table };"
}
{
	array gStageKcg stage.kcg
	array gStageMap stage.tmap
	array gFrontKcg front.kcg
	array gFrontMap front.tmap
	array gFightClut fight.clpk
	array gEffectSsg effect.ssg
	array gEffectFrm effect.frm
	array gEffectAnm effect.anm
	poses gSmilodonSsg smilodon 6
	array gSmilodonFrm smilodon.frm
	array gSmilodonAnm smilodon.anm
	poses gMoaSsg moa 6
	array gMoaFrm moa.frm
	array gMoaAnm moa.anm
	sound gHitPsg bomb.psg
	sound gSwingPsg jump.psg
	sound gStartPsg whistle.psg
} > data.c

huzcc -O2 -W3 -o ../fight.ex $SRC/*.c $PSG/psg.c data.c -lhuz
echo "build/samples/fight.ex"
