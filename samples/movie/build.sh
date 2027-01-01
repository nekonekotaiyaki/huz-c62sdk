#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: CD から動画を再生する見本を作る。build/samples/ に、movie.ex と、CD のイメージ（movie.cde）ができる
#
# 必要なもの（どれも PATH にあること）:
#   huzcc               配る形の huz/bin。ライブラリとヘッダーは、隣の huz/lib と huz/include から使われる
#   movieconv、cdmake   同じ huz/bin
#   ffmpeg              movieconv が使う
#   iconv               題名を、シフトJIS にする（MSYS2 には、初めからある）
#
# 使い方: bash samples/movie/build.sh [動画]     省略すると、samples/movie/c62.mp4
#
# CD の中身（1セクター 2048 バイト）
#   0       登録ブロック。cdmake が作る。これがあると、BIOS のメニューから起動できる
#   1       インフォメーションブロック。下の info で作る。終わりの 1024 バイトは、ゲームが自由に使える
#   2〜     プログラム
#   その次  動画。位置は、インフォメーションブロックに書いておいて、プログラムが読む
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/../.."
MOVIE=$(realpath "${1:-samples/movie/c62.mp4}")
SRC=$PWD/samples/movie
mkdir -p build/samples/obj build/samples/movie
cd build/samples/obj			# 途中の .o は、ここにできる

# プログラム。.ex は huzdb から、.bin は CD から起動するためのもの（中身は同じ）
huzcc -O2 -W3 -o ../movie.ex $SRC/main.c $SRC/movie.c $SRC/cd.c $SRC/screen.c $SRC/text.c $SRC/pad.c -lhuz
huzcc -O2 -W3 -o ../movie/movie.bin -LK"-B" $SRC/main.c $SRC/movie.c $SRC/cd.c $SRC/screen.c $SRC/text.c $SRC/pad.c -lhuz
cd ../movie

# 動画。1秒に 20 コマ、音は 16kHz。2倍速の CD（1秒に 300KB）で間に合うように、--qc と --frame で調整する
movieconv mix --frame=20 --sample=16 -o movie "$MOVIE"

# le32 数...   リトルエンディアンの 32 ビットで出す
le32() {
	for n in "$@"; do
		printf "$(printf '\\x%02x\\x%02x\\x%02x\\x%02x' $((n & 255)) $((n >> 8 & 255)) $((n >> 16 & 255)) $((n >> 24 & 255)))"
	done
}
# text バイト数 文字列   シフトJIS にして、余りを 0 で埋めて出す
text() {
	{ printf '%s' "$2" | iconv -f UTF-8 -t CP932; head -c "$1" /dev/zero; } | head -c "$1"
}
# インフォメーションブロック。並びは、huz-c62env の docs/rom-design.md にある
info() {
	text 32 "C62 動画の見本"
	le32 $PROGRAM_TOP $PROGRAM_SIZE 0x8000 0x8000		# 位置、セクター数、読み込み先、実行を始める番地
	text 4 "FSW"										# メーカー ID。フリーソフトは FSW
	text 60 "Huz Project"
	le32 0 0x00010100									# ボリューム番号、バージョン（1.00）と国（1 = 日本）
	text 8 "20270101"
	head -c $((1024 - 128)) /dev/zero
	text 4 "MOVI"										# ここから、ゲームが自由に使えるところ
	le32 $((PROGRAM_TOP + PROGRAM_SIZE))
	head -c 1016 /dev/zero
}
PROGRAM_TOP=2
PROGRAM_SIZE=$((($(wc -c < movie.bin) + 2047) / 2048))
info > info.bin
cdmake --regist regist.bin

cat > movie.inf << 'INF'
[drives]
	here=.
[tracks]
	track1
[data.track1]
mode = 1
	here:regist.bin
	here:info.bin
	here:movie.bin
	here:movie.mix
INF
cdmake movie.inf
mv -f CDEM.CDE movie.cde
echo "build/samples/movie.ex"
echo "build/samples/movie/movie.cde"
