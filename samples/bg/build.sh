#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: BG の見本帳を作る。build/samples/bg.ex ができる
#
# 必要なもの:
#   huzcc      PATH にあること（配る形の huz/bin。ライブラリとヘッダーは、隣の huz/lib と huz/include から使われる）
#   od、sed    ファイルを、C の配列に直す（MSYS2 には、初めからある）
#
# 使い方: bash samples/bg/build.sh
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/samples/obj_bg
cd build/samples/obj_bg			# 途中の .o と、data.c は、ここにできる
SRC=../../../samples/bg

# array 配列の名前 ファイル
# ファイルの中身を、16bit ずつ、そのまま配列にする
array() {
	echo "const unsigned short $1[] = {"
	od -An -v -tu2 $SRC/art/$2 | sed 's/  *\([0-9][0-9]*\)/\1,/g'
	echo "};"
}
{
	array gSeaKcg sea.kcg
	array gSeaMap sea.tmap
	array gSeaClut sea.clpk
	array gPoleKcg pole.kcg
	array gPoleMap pole.tmap
	array gBoardKcg board.kcg
	array gBoardClut board.clpk
	array gRoadKcg road.kcg
	array gRoadMap road.tmap
	array gRoadClut road.clpk
	array gTrainSsg train.ssg
	array gSkyKcg sky.kcg
	array gSkyMap sky.tmap
	array gDungeonScg dungeon.scg
	array gDungeonMap dungeon.tmap
	array gHeroSsg hero.ssg
	array gShadeKcg shade.kcg
	array gShadeMap shade.tmap
	array gTorchClut torch.clpk
	array gTownKcg town.kcg
	array gTownMap town.tmap
	array gFarKcg far.kcg
	array gFarMap far.tmap
	array gWaterScg water.scg
	array gWaterMap water.tmap
	array gSwimSsg swim.ssg
	array gWaterClut water.clpk
} > data.c

huzcc -O2 -W3 -o ../bg.ex $SRC/*.c data.c -lhuz
echo "build/samples/bg.ex"
