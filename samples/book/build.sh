#!/bin/bash
#---------------------------------------------------------------------------------------------------
# File		: build.sh
# Desc		: CD からメインメモリに読み込む見本を作る。build/samples/ に、book.ex と、CD のイメージ（book/book.cde）ができる
#
# 必要なもの（どれも PATH にあること）:
#   huzcc               配る形の huz/bin。ライブラリとヘッダーは、隣の huz/lib と huz/include から使われる
#   imageconv、cdmake   同じ huz/bin
#   iconv               お話と題名を、シフトJIS にする（MSYS2 には、初めからある）
#
# 使い方: bash samples/book/build.sh
#         コマンドプロンプトでも、頭の bash を省かないこと（省くと、別の画面が開いて、PATH が引き継がれない）
#
# CD の中身（1セクター 2048 バイト）
#   0       登録ブロック。cdmake が作る。これがあると、BIOS のメニューから起動できる
#   1       インフォメーションブロック。下の info で作る。終わりの 1024 バイトは、ゲームが自由に使える
#   2〜     読み込むファイル。位置と大きさの表（files.h）を、ここで作って、プログラムに入れる
#   その次  プログラム。表ができてから作るので、最後に置く
#---------------------------------------------------------------------------------------------------
set -e
cd "$(dirname "$0")/../.."
SRC=$PWD/samples/book
mkdir -p build/samples/obj build/samples/book
cd build/samples/book

# ファイル。絵は、KING の BG にそのまま送れる形（64K色、1ドット2バイト）
PAGES="page1 page2 page3 page4"
iconv -f UTF-8 -t CP932 $SRC/story.txt > story.dat
for page in $PAGES; do
	imageconv c6272 --bpp=16 -o $page $SRC/$page.bmp
done
FILES="story.dat"
for page in $PAGES; do
	FILES="$FILES $page.kpic"
done

# sectors ファイル   セクターの数（端数は切り上げ）
sectors() {
	echo $((($(wc -c < "$1") + 2047) / 2048))
}
# 位置と大きさの表
PROGRAM_TOP=2
{
	echo "// build.sh が作ったファイル。CD の中の、ファイルの位置と大きさ（セクターの数）"
	echo "typedef struct _FILEINFO {"
	echo "	int	sector;"
	echo "	int	count;"
	echo "} FILEINFO;"
	echo "#define	FILE_STORY		(0)"
	echo "#define	FILE_PAGE		(1)			// ここから、1ページずつ"
	echo "#define	FILE_PAGE_COUNT	($(echo $PAGES | wc -w))"
	echo "static const FILEINFO gFiles[] = {"
	for file in $FILES; do
		echo "	{ $PROGRAM_TOP, $(sectors $file) },		// $file"
		PROGRAM_TOP=$((PROGRAM_TOP + $(sectors $file)))
	done
	echo "};"
} > files.h

# プログラム。.ex は huzdb から、.bin は CD から起動するためのもの（中身は同じ）
cd ../obj						# 途中の .o は、ここにできる
SOURCES="$SRC/main.c $SRC/cd.c $SRC/screen.c $SRC/art.c $SRC/text.c $SRC/pad.c"
huzcc -O2 -W3 -I../book -o ../book.ex $SOURCES -lhuz
huzcc -O2 -W3 -I../book -o ../book/book.bin -LK"-B" $SOURCES -lhuz
cd ../book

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
	text 32 "機関車の絵本"
	le32 $PROGRAM_TOP $(sectors book.bin) 0x8000 0x8000	# 位置、セクター数、読み込み先、実行を始める番地
	text 4 "FSW"										# メーカー ID。フリーソフトは FSW
	text 60 "Huz Project"
	le32 0 0x00010100									# ボリューム番号、バージョン（1.00）と国（1 = 日本）
	text 8 "20270101"
	head -c $((1024 - 128)) /dev/zero
	text 4 "BOOK"										# ここから、ゲームが自由に使えるところ
	head -c 1020 /dev/zero
}
info > info.bin
cdmake --regist regist.bin

{
	echo "[drives]"
	echo "	here=."
	echo "[tracks]"
	echo "	track1"
	echo "[data.track1]"
	echo "mode = 1"
	for file in regist.bin info.bin $FILES book.bin; do
		echo "	here:$file"
	done
} > book.inf
cdmake book.inf
mv -f CDEM.CDE book.cde
echo "build/samples/book.ex"
echo "build/samples/book/book.cde"
