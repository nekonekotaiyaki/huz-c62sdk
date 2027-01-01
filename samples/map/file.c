//--------------------------------------------------------------------------------------------------
// File		: file.c
// Desc		: huz-ace と imageconv のファイルを、チップに送る
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "file.h"

// 見出し（16bit ずつ数えた場所）
#define	HEAD_WIDTH			(2)				// 絵ならドット数、.tmap ならマスの数、.clpk なら本数
#define	HEAD_HEIGHT			(3)
#define	HEAD_BYTES_LOW		(4)				// .ssg、.scg、.kcg の、中身のバイト数
#define	HEAD_BYTES_HIGH		(5)
#define	HEAD_WORDS			(8)				// ここから中身

// .clpk の目次。1本ごとに2つ
#define	CLUT_START			(0)				// 送り先の番号
#define	CLUT_COUNT			(1)				// 色の数
#define	CLUT_ENTRY			(2)

#define	MAP_LINE_MAX		(128)			// マップの横のマスの数の上限

static int PictureWords(const unsigned short *file);
static void MakeLine(const unsigned short *file, int y, int tile, unsigned short *line);

//--------------------------------------------------------------------------------------------------
// PictureWords
// Desc		: 絵のファイルの、中身の大きさを求める
// Param	: ファイル
// Return	: ワード数
//--------------------------------------------------------------------------------------------------
static int PictureWords(const unsigned short *file)
{
	return ((file[HEAD_BYTES_LOW] | (file[HEAD_BYTES_HIGH] << 16)) >> 1);
}
//--------------------------------------------------------------------------------------------------
// MakeLine
// Desc		: マップの1行に、絵を置いた場所の番号を足す
//			: .tmap の番号は、絵の先頭が 0。足しても、上の4ビット（パレットの番号）は変わらない
// Param	: ファイル
//			: 行
//			: 絵の先頭の、キャラクターの番号
//			: 受け取る場所
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeLine(const unsigned short *file, int y, int tile, unsigned short *line)
{
	const unsigned short *cell;
	int width;
	int x;

	width = file[HEAD_WIDTH];
	cell = file + HEAD_WORDS + y * width;
	for (x = 0; x < width; x++) {
		line[x] = cell[x] + tile;
	}
}
//--------------------------------------------------------------------------------------------------
// filePictureToSup
// Desc		: .scg か .ssg を、HuC6270 の VRAM に送る
// Param	: ファイル
//			: チップ（0 か 1）
//			: VRAM のアドレス
// Return	: なし
//--------------------------------------------------------------------------------------------------
void filePictureToSup(const unsigned short *file, int chip, int address)
{
	sup_write_vram(chip, address, file + HEAD_WORDS, PictureWords(file));
}
//--------------------------------------------------------------------------------------------------
// filePictureToKing
// Desc		: .kcg を、KRAM に送る
// Param	: ファイル
//			: KRAM のアドレス
// Return	: なし
//--------------------------------------------------------------------------------------------------
void filePictureToKing(const unsigned short *file, int address)
{
	king_write_kram(KING_KRAM_ADDRESS(0, address, 1), file + HEAD_WORDS, PictureWords(file));
}
//--------------------------------------------------------------------------------------------------
// fileMapToSup
// Desc		: .tmap を、HuC6270 の BG の表に送る。表の横幅は、マップと同じにしておくこと
// Param	: ファイル
//			: チップ
//			: VRAM のアドレス
//			: 絵の先頭の、キャラクターの番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
void fileMapToSup(const unsigned short *file, int chip, int address, int tile)
{
	unsigned short line[MAP_LINE_MAX];
	int y;

	for (y = 0; y < file[HEAD_HEIGHT]; y++) {
		MakeLine(file, y, tile, line);
		sup_write_vram(chip, address + y * file[HEAD_WIDTH], line, file[HEAD_WIDTH]);
	}
}
//--------------------------------------------------------------------------------------------------
// fileMapToKing
// Desc		: .tmap を、KING の BG の表に送る
// Param	: ファイル
//			: KRAM のアドレス
//			: 絵の先頭の、キャラクターの番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
void fileMapToKing(const unsigned short *file, int address, int tile)
{
	unsigned short line[MAP_LINE_MAX];
	int y;

	for (y = 0; y < file[HEAD_HEIGHT]; y++) {
		MakeLine(file, y, tile, line);
		king_write_kram(KING_KRAM_ADDRESS(0, address + y * file[HEAD_WIDTH], 1), line, file[HEAD_WIDTH]);
	}
}
//--------------------------------------------------------------------------------------------------
// fileClut
// Desc		: .clpk の1本を、パレットに送る。送り先は、huz-ace で決めてある
// Param	: ファイル
//			: 何本目か（0 から）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void fileClut(const unsigned short *file, int no)
{
	const unsigned short *entry;
	const unsigned short *colors;
	int i;

	// 色は、目次のあとに、目次の順に続いている
	entry = file + HEAD_WORDS;
	colors = entry + file[HEAD_WIDTH] * CLUT_ENTRY;
	for (i = 0; i < no; i++) {
		colors += entry[CLUT_COUNT];
		entry += CLUT_ENTRY;
	}
	nt_write_palette(entry[CLUT_START], colors, entry[CLUT_COUNT]);
}
