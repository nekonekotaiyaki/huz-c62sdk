#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: SDK を作る。できたものは、build/ の下に、配るときと同じ並び（lib/ など）で置く
#
# 必要なもの:
#   huzas、huzcc（huzcp、huzc も）、huzlib
#              PATH にあること（huz-c62dev。ほかの場所なら、環境変数 HUZAS、HUZCC、HUZLIB）
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/.."
OUT=build/lib
OBJ=build/obj
HUZAS=${HUZAS:-huzas}
HUZCC=${HUZCC:-huzcc}
HUZLIB=${HUZLIB:-huzlib}

# 起動コード
mkdir -p "$OUT" "$OBJ"
"$HUZAS" -o "$OUT/_startup.o" src/startup/startup.s
"$HUZAS" -o "$OUT/_stack.o" src/startup/stack.s
echo "$OUT/_startup.o"
echo "$OUT/_stack.o"

# ライブラリ。使ったものだけがリンクされるように、1つのソースを1つのオブジェクトにする
rm -f "$OUT/huz.a"
for f in src/lib/*.c; do
	o=$OBJ/$(basename "$f" .c).o
	"$HUZCC" -O2 -W3 -Iinclude -Isrc/lib -c"$o" "$f"
	"$HUZLIB" "$OUT/huz.a" "$o"
done
echo "$OUT/huz.a"

# 拡張ライブラリ。使うゲームだけがリンクする
rm -f "$OUT/huzx3d.a"
for f in src/huzx3d/*.c; do
	o=$OBJ/huzx3d_$(basename "$f" .c).o
	"$HUZCC" -O2 -W3 -Iinclude -Isrc/huzx3d -c"$o" "$f"
	"$HUZLIB" "$OUT/huzx3d.a" "$o"
done
echo "$OUT/huzx3d.a"

# ROM の BIOS を呼ぶライブラリ。使うゲームだけがリンクする
for n in pio fsys; do
	rm -f "$OUT/$n.a"
	"$HUZAS" -o "$OBJ/$n.o" src/$n/$n.s
	"$HUZLIB" "$OUT/$n.a" "$OBJ/$n.o"
	echo "$OUT/$n.a"
done
