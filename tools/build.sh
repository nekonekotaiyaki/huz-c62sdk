#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: SDK を作る。できたものは、build/ の下に、配るときと同じ並び（lib/ など）で置く
#
# 必要なもの:
#   huzas      PATH にあること（huz-c62dev。ほかの場所なら、環境変数 HUZAS）
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/.."
OUT=build/lib
HUZAS=${HUZAS:-huzas}

mkdir -p "$OUT"
"$HUZAS" -o "$OUT/_startup.o" src/startup/startup.s
"$HUZAS" -o "$OUT/_stack.o" src/startup/stack.s
echo "$OUT/_startup.o"
echo "$OUT/_stack.o"
