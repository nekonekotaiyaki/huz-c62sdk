//--------------------------------------------------------------------------------------------------
// File		: text.c
// Desc		: 字と枠。HuC6270 の BG を、1枚の絵のように使う
//			: 画面のタイルの1つずつに、別々のパターンを割り当てておく。字を描くときは、その場所のパターンを書き換える
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/nt.h>
#include <huz/sup.h>
#include "screen.h"
#include "text.h"

// ROM のフォントのアドレスを返す BIOS。code は、ANK かシフトJIS
#define	FONT_ADDRESS(code, set)	(((unsigned char *(*)(int, int))0xFFF0000C)(code, set))
#define	FONT_KANJI_12X12		(1)		// 1行12ビットを、すき間なく詰めてある
#define	FONT_ANK_6X12			(3)		// 1行1バイト
#define	FONT_H					(12)
#define	KANJI_W					(12)
#define	ANK_W					(6)

#define	TILE_DOTS				(8)
#define	TILE_WORDS				(16)
#define	MAP_W					(32)
#define	TILE_NO(address)		((address) >> 4)

// 枠の部品。角、辺、中の順に、左上から右下へ9個
#define	PARTS_W					(3)
#define	PARTS_COUNT				(PARTS_W * PARTS_W)

#define	LINE_DOTS				(TEXT_LINE_H * TILE_DOTS)
#define	TEXT_LEFT				(4)		// 板の左端から、字までのドット数
#define	TEXT_TOP				(2)

// タイルの色1が字、色2が板、色3が枠。色0は透明
// パレットの最初の色（0番）は、どの面も透明なところに出る。0 は黒ではなく緑なので、黒を入れておく
static const unsigned short sColor[TEXT_COLOR_COUNT][4] = {
	{ NT_COLOR(0, 8, 8), NT_COLOR(255, 8, 8), NT_COLOR(47, 10, 8), NT_COLOR(178, 10, 7) },		// TEXT_NORMAL
	{ 0, NT_COLOR(220, 4, 10), NT_COLOR(47, 10, 8), NT_COLOR(178, 10, 7) },		// TEXT_TITLE
	{ 0, NT_COLOR(152, 9, 7), NT_COLOR(47, 10, 8), NT_COLOR(178, 10, 7) },		// TEXT_DIM
	{ 0, NT_COLOR(44, 7, 9), NT_COLOR(216, 5, 10), NT_COLOR(245, 7, 8) },		// TEXT_SELECT
	{ 0, NT_COLOR(255, 8, 8), NT_COLOR(71, 7, 12), NT_COLOR(192, 7, 11) },		// TEXT_WARN
};

static int IsKanji(int c);
static void DrawGlyph(unsigned char bits[][TEXT_W], int x, const unsigned char *glyph, int isKanji);
static void LoadParts(void);

//--------------------------------------------------------------------------------------------------
// IsKanji
// Desc		: シフトJIS の、2バイトの字の1バイト目か
// Param	: 文字コード
// Return	: 2バイトの字なら 0 以外
//--------------------------------------------------------------------------------------------------
static int IsKanji(int c)
{
	return (((c >= 0x81) && (c <= 0x9F)) || ((c >= 0xE0) && (c <= 0xFC)));
}
//--------------------------------------------------------------------------------------------------
// DrawGlyph
// Desc		: 字を1つ描く
// Param	: 描く先。1ビットが1ドット
//			: X（ドット）
//			: フォント
//			: 漢字なら 0 以外
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawGlyph(unsigned char bits[][TEXT_W], int x, const unsigned char *glyph, int isKanji)
{
	unsigned char *to;
	unsigned int line;
	int column;
	int i;

	column = x >> 3;
	for (i = 0; i < FONT_H; i++) {
		// 1行を、左端が最上位の24ビットにして、8で割った余りだけ右にずらす
		if (!isKanji) {
			line = (unsigned int)glyph[i] << 16;
		}
		else if ((i & 1) == 0) {
			line = ((unsigned int)glyph[0] << 16) | ((unsigned int)(glyph[1] & 0xF0) << 8);
		}
		else {
			line = ((unsigned int)(glyph[1] & 0x0F) << 20) | ((unsigned int)glyph[2] << 12);
			glyph += 3;
		}
		line >>= x & 7;
		to = &bits[TEXT_TOP + i][column];
		to[0] |= (unsigned char)(line >> 16);
		if (column + 1 < TEXT_W) {
			to[1] |= (unsigned char)(line >> 8);
		}
		if (column + 2 < TEXT_W) {
			to[2] |= (unsigned char)line;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// LoadParts
// Desc		: 枠の部品を作って、VRAM に置く。角は、1ドット丸める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadParts(void)
{
	unsigned short tile[TILE_WORDS];
	int color;
	int left;
	int top;
	int i;
	int x;
	int y;

	for (i = 0; i < PARTS_COUNT; i++) {
		for (y = 0; y < TILE_DOTS; y++) {
			tile[y] = 0;
			tile[TILE_DOTS + y] = 0;
			for (x = 0; x < TILE_DOTS; x++) {
				// 枠の外側の線から、何ドット内側か
				left = ((i % PARTS_W) == 0) ? x : (((i % PARTS_W) == PARTS_W - 1) ? (TILE_DOTS - 1 - x) : TILE_DOTS);
				top = ((i / PARTS_W) == 0) ? y : (((i / PARTS_W) == PARTS_W - 1) ? (TILE_DOTS - 1 - y) : TILE_DOTS);
				color = 2;
				if ((left == 0) || (top == 0) || ((left == 1) && (top == 1))) {
					color = (left + top == 0) ? 0 : 3;
				}
				tile[y] |= (((color & 1) << 7) | ((color >> 1) << 15)) >> x;
			}
		}
		sup_write_vram(0, SCREEN_VRAM_PARTS + i * TILE_WORDS, tile, TILE_WORDS);
	}
}
//--------------------------------------------------------------------------------------------------
// textInit
// Desc		: 使えるようにする。screenInit から呼ばれる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void textInit(void)
{
	int i;

	for (i = 0; i < TEXT_COLOR_COUNT; i++) {
		nt_write_palette(SCREEN_PALETTE_TEXT + i * 16, sColor[i], 4);
	}
	sup_fill_vram(0, SCREEN_VRAM_BLANK, 0, TILE_WORDS);
	LoadParts();
	textClear(0, 0, MAP_W, MAP_W);
}
//--------------------------------------------------------------------------------------------------
// textClear
// Desc		: 透明に戻す
// Param	: X
//			: Y
//			: 幅
//			: 高さ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void textClear(int x, int y, int w, int h)
{
	int i;

	for (i = 0; i < h; i++) {
		sup_fill_vram(0, SCREEN_VRAM_MAP + (y + i) * MAP_W + x, SUP_TILE(0, TILE_NO(SCREEN_VRAM_BLANK)), w);
	}
}
//--------------------------------------------------------------------------------------------------
// textWindow
// Desc		: 枠を描く。中は板で埋める
// Param	: X
//			: Y
//			: 幅
//			: 高さ
//			: TEXT_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
void textWindow(int x, int y, int w, int h, int color)
{
	unsigned short line[TEXT_W];
	int parts;
	int i;
	int k;

	for (i = 0; i < h; i++) {
		parts = TILE_NO(SCREEN_VRAM_PARTS) + ((i == 0) ? 0 : ((i == h - 1) ? 2 : 1)) * PARTS_W;
		for (k = 0; k < w; k++) {
			line[k] = SUP_TILE(color, parts + ((k == 0) ? 0 : ((k == w - 1) ? 2 : 1)));
		}
		sup_write_vram(0, SCREEN_VRAM_MAP + (y + i) * MAP_W + x, line, w);
	}
}
//--------------------------------------------------------------------------------------------------
// textLine
// Desc		: 1行を描く。入りきらない字は、描かない
// Param	: X
//			: Y
//			: 幅
//			: TEXT_*
//			: 文字列（シフトJIS）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void textLine(int x, int y, int w, int color, const char *text)
{
	unsigned char bits[LINE_DOTS][TEXT_W];
	unsigned short tile[TILE_WORDS];
	unsigned short map[TEXT_W];
	const unsigned char *s;
	const unsigned char *glyph;
	int no;
	int width;
	int dot;
	int i;
	int k;
	int row;

	for (i = 0; i < LINE_DOTS; i++) {
		for (k = 0; k < w; k++) {
			bits[i][k] = 0;
		}
	}
	dot = TEXT_LEFT;
	for (s = (const unsigned char *)text; *s != 0; s++) {
		if (IsKanji(s[0]) && (s[1] != 0)) {
			width = KANJI_W;
			glyph = FONT_ADDRESS((s[0] << 8) | s[1], FONT_KANJI_12X12);
			s++;
		}
		else {
			width = ANK_W;
			glyph = FONT_ADDRESS(s[0], FONT_ANK_6X12);
		}
		if (dot + width > w * TILE_DOTS) {
			break;
		}
		if (glyph != 0) {						// フォントのない字は、0 が返る
			DrawGlyph(bits, dot, glyph, width == KANJI_W);
		}
		dot += width;
	}

	// 字は色1、ほかは色2
	for (row = 0; row < TEXT_LINE_H; row++) {
		no = TILE_NO(SCREEN_VRAM_TEXT) + (y + row) * TEXT_W + x;
		for (k = 0; k < w; k++) {
			for (i = 0; i < TILE_DOTS; i++) {
				tile[i] = bits[row * TILE_DOTS + i][k] | ((~bits[row * TILE_DOTS + i][k] & 0xFF) << 8);
				tile[TILE_DOTS + i] = 0;
			}
			sup_write_vram(0, (no + k) * TILE_WORDS, tile, TILE_WORDS);
			map[k] = SUP_TILE(color, no + k);
		}
		sup_write_vram(0, SCREEN_VRAM_MAP + (y + row) * MAP_W + x, map, w);
	}
}
//--------------------------------------------------------------------------------------------------
// textAdd
// Desc		: 文字列を足す
// Param	: 足すところ
//			: 文字列
// Return	: 終わりの 0 のところ
//--------------------------------------------------------------------------------------------------
char *textAdd(char *p, const char *text)
{
	while (*text != 0) {
		*p++ = *text++;
	}
	*p = 0;
	return (p);
}
//--------------------------------------------------------------------------------------------------
// textAddNumber
// Desc		: 数を足す
// Param	: 足すところ
//			: 値（0 以上）
//			: 桁数。値のほうが長ければ、値の桁数になる
//			: 足りない桁を埋める文字
// Return	: 終わりの 0 のところ
//--------------------------------------------------------------------------------------------------
char *textAddNumber(char *p, int value, int digits, char space)
{
	char number[12];
	int count;

	count = 0;
	do {
		number[count++] = (char)('0' + value % 10);
		value /= 10;
	} while (value != 0);
	while (digits > count) {
		*p++ = space;
		digits--;
	}
	while (count > 0) {
		*p++ = number[--count];
	}
	*p = 0;
	return (p);
}
