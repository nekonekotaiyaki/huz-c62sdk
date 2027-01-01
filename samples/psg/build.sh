#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: huz-mml で作った曲と効果音を鳴らす見本を作る。build/samples/psg.ex ができる
#			: song/ と se/ にある .psg を、全部入れる。足すときは、ファイルを置くだけでよい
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

# list 一覧の名前 数の名前 フォルダー
# フォルダーの .psg を、そのまま配列にして、ファイルの名前と一緒に並べる
list() {
	local table="" no=0 file
	for file in "$SRC/$3"/*.psg; do
		if [ ! -f "$file" ]; then
			echo "samples/psg/$3/ に、.psg がありません" >&2
			exit 1
		fi
		echo "static const unsigned char s$1$no[] = {"
		od -An -v -tu1 "$file" | sed 's/  *\([0-9][0-9]*\)/\1,/g'
		echo "};"
		table="$table	{ \"$(basename "$file" .psg)\", s$1$no },
"
		no=$((no + 1))
	done
	echo "const DATA g$1[] = {"
	printf '%s' "$table"
	echo "};"
	echo "const int $2 = $no;"
}
{
	echo '#include "data.h"'
	list Songs gSongCount song
	list Ses gSeCount se
} > data.c

huzcc -O2 -W3 -I$SRC -o ../psg.ex $SRC/main.c $SRC/psg.c $SRC/pad.c $SRC/screen.c $SRC/text.c data.c -lhuz
echo "build/samples/psg.ex"
