//--------------------------------------------------------------------------------------------------
// File		: sprite.c
// Desc		: HuC6273 のスプライトのラッパー。字と煙
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/aurora.h>
#include "font.h"
#include "sprite.h"
#include "view.h"

#define	SPRITE_MAX			(192)

// テクスチャのメモリ。バンク0 に絵とスプライトの表。3D の形は、バンク1 から
#define	BANK_ART			(0)
#define	TEXEL(x, y)			(((y) * 256 + (x)) * 2)		// unpacked のアドレス
#define	ART_FONT_Y			(0)			// 字。8x8 を横に 32
#define	FONT_COLUMNS		(32)
#define	FONT_ROWS			(FONT_COUNT / FONT_COLUMNS)
#define	FONT_DOTS			(8)
#define	ART_PUFF_Y			(64)		// 煙。32x32 を、薄さの順に横に並べて、種類ごとに縦に並べる
#define	PUFF_DOTS			(32)
#define	PUFF_CIRCLES		(5)
#define	TABLE_FIRST			(1024)		// 表の場所。バンクの後ろ半分

// Hidden clear（AURORA_CLEAR_HIDDEN）のときは、これを立てないと、描いていない所とみなされる
#define	SCT_DRAWN			(AURORA_SCT_FLAG_SET(3))

// 煙の形。丸を重ねる。(x, y, 半径)
static const signed char sCircle[PUFF_CIRCLES][3] = {
	{ 16, 17, 11 }, { 8, 19, 7 }, { 24, 20, 7 }, { 12, 9, 7 }, { 21, 11, 8 },
};

// 薄くするための、抜く順番
static const unsigned char sDither[4][4] = {
	{ 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 },
};

static unsigned short sTable[SPRITE_MAX][AURORA_SCT_WORDS];
static int sCount;

static void LoadFont(int color);
static void LoadPuff(int kind, int thin);
static unsigned short *NewSprite(void);

//--------------------------------------------------------------------------------------------------
// LoadFont
// Desc		: 字を、テクスチャのメモリに置く。右下に影を付ける
// Param	: TEXT_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadFont(int color)
{
	unsigned short line[FONT_DOTS];
	int text;
	int above;
	int left;
	int top;
	int i;
	int x;
	int y;

	for (i = 0; i < FONT_COUNT; i++) {
		left = (i % FONT_COLUMNS) * FONT_DOTS;
		top = ART_FONT_Y + (color * FONT_ROWS + i / FONT_COLUMNS) * FONT_DOTS;
		above = 0;
		for (y = 0; y < FONT_DOTS; y++) {
			text = (y < FONT_H) ? (gFont[i][y] << 2) : 0;		// 5ドットの字を、左から2ドット目に置く
			for (x = 0; x < FONT_DOTS; x++) {
				line[x] = 0;
				if (((above >> 1) & (0x80 >> x)) != 0) {
					line[x] = PALETTE_3D(COLOR_TEXT, 0);
				}
				if ((text & (0x80 >> x)) != 0) {
					line[x] = PALETTE_3D(COLOR_TEXT, 1 + color);
				}
			}
			aurora_write_texture_unpacked(BANK_ART, TEXEL(left, top + y), line, FONT_DOTS);
			above = text;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// LoadPuff
// Desc		: 煙の絵を作って、テクスチャのメモリに置く。半透明の代わりに、点を抜いて薄く見せる
// Param	: PUFF_*
//			: 薄さ
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadPuff(int kind, int thin)
{
	unsigned short line[PUFF_DOTS];
	int depth;
	int light;
	int radius;
	int dx;
	int dy;
	int d;
	int i;
	int x;
	int y;

	for (y = 0; y < PUFF_DOTS; y++) {
		for (x = 0; x < PUFF_DOTS; x++) {
			// 丸の、ふちからの深さ（0〜32）と、光の当たりぐあい（右上が明るい）
			depth = 0;
			light = 0;
			for (i = 0; i < PUFF_CIRCLES; i++) {
				dx = x - sCircle[i][0];
				dy = y - sCircle[i][1];
				radius = sCircle[i][2];
				d = (radius * radius - dx * dx - dy * dy) * 32 / (radius * radius);
				if (d > depth) {
					depth = d;
					light = (dx - dy) * 4 / radius;
				}
			}
			line[x] = 0;
			if (depth > sDither[y & 3][x & 3] * (thin + 1) * 3 / 4 + thin * 4) {
				light += (kind == PUFF_WHITE) ? 10 : 5;
				line[x] = PALETTE_3D(COLOR_SMOKE, (light > 15) ? 15 : light);
			}
		}
		aurora_write_texture_unpacked(BANK_ART, TEXEL(thin * PUFF_DOTS, ART_PUFF_Y + kind * PUFF_DOTS + y), line, PUFF_DOTS);
	}
}
//--------------------------------------------------------------------------------------------------
// spriteInit
// Desc		: 絵を作って、使えるようにする。viewInit から呼ばれる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void spriteInit(void)
{
	int i;
	int j;

	aurora_write_reg(AURORA_SPRITE_CLIP_LEFT, 0);
	aurora_write_reg(AURORA_SPRITE_CLIP_TOP, 0);
	aurora_write_reg(AURORA_SPRITE_CLIP_RIGHT, SCREEN_W - 1);
	aurora_write_reg(AURORA_SPRITE_CLIP_BOTTOM, SCREEN_H - 1);
	for (i = 0; i < TEXT_COLOR_COUNT; i++) {
		LoadFont(i);
	}
	for (i = 0; i < PUFF_KIND_COUNT; i++) {
		for (j = 0; j < PUFF_THIN_COUNT; j++) {
			LoadPuff(i, j);
		}
	}
	sCount = 0;
}
//--------------------------------------------------------------------------------------------------
// NewSprite
// Desc		: 表の、次の1個をもらう
// Param	: なし
// Return	: 1個分。0 は、いっぱい
//--------------------------------------------------------------------------------------------------
static unsigned short *NewSprite(void)
{
	if (sCount >= SPRITE_MAX) {
		return (0);
	}
	sCount++;
	return (sTable[sCount - 1]);
}
//--------------------------------------------------------------------------------------------------
// spriteText
// Desc		: 字を書く。奥行きは見ないので、いつも 3D の手前
// Param	: 左上の X（ドット）
//			: Y
//			: 字（0x20〜0x5F）
//			: TEXT_*
//			: 大きさの倍率
// Return	: なし
//--------------------------------------------------------------------------------------------------
void spriteText(int x, int y, const char *text, int color, int scale)
{
	unsigned short *sct;
	int no;

	for (; *text != 0; text++, x += FONT_DOTS * scale) {
		no = *text - FONT_FIRST;
		if (no == 0) {
			continue;
		}
		sct = NewSprite();
		if (sct == 0) {
			return;
		}
		sct[0] = AURORA_SCT_SCAN | BANK_ART;
		sct[1] = SCT_DRAWN;
		sct[2] = x;
		sct[3] = y;
		sct[4] = AURORA_SCT_SIZE(FONT_DOTS * scale, FONT_DOTS * scale);
		sct[5] = AURORA_SCT_POS((no % FONT_COLUMNS) * FONT_DOTS, ART_FONT_Y + (color * FONT_ROWS + no / FONT_COLUMNS) * FONT_DOTS);
		sct[6] = 0;
		sct[7] = AURORA_SCT_SIZE(FONT_DOTS, FONT_DOTS);
		sct[8] = 0;
		sct[9] = 0;
		sct[10] = 256 / scale;
		sct[11] = 0;
	}
}
//--------------------------------------------------------------------------------------------------
// spritePuff
// Desc		: 煙を1つ描く。3D の物より奥なら、隠れる
// Param	: 真ん中の X（ドット）
//			: Y
//			: 大きさ（ドット）
//			: 奥行き（viewProject の値）
//			: PUFF_*
//			: 薄さ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void spritePuff(int x, int y, int size, int z, int kind, int thin)
{
	unsigned short *sct;

	x -= size / 2;
	y -= size / 2;
	if ((size < 2) || (size > 128) || (x <= -size) || (x >= SCREEN_W) || (y <= -size) || (y >= SCREEN_H)) {
		return;
	}
	sct = NewSprite();
	if (sct == 0) {
		return;
	}
	sct[0] = AURORA_SCT_SCAN | BANK_ART;
	sct[1] = AURORA_SCT_Z_COMPARE | SCT_DRAWN;
	sct[2] = x;
	sct[3] = y;
	sct[4] = AURORA_SCT_SIZE(size, size);
	sct[5] = AURORA_SCT_POS(thin * PUFF_DOTS, ART_PUFF_Y + kind * PUFF_DOTS);
	sct[6] = z;
	sct[7] = AURORA_SCT_SIZE(PUFF_DOTS, PUFF_DOTS);
	sct[8] = 0;
	sct[9] = 0;
	sct[10] = PUFF_DOTS * 256 / size;
	sct[11] = 0;
}
//--------------------------------------------------------------------------------------------------
// spriteDraw
// Desc		: たまったスプライトを描いて、終わるのを待つ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void spriteDraw(void)
{
	if (sCount == 0) {
		return;
	}
	aurora_write_texture_packed(BANK_ART, TABLE_FIRST * AURORA_SCT_WORDS * 2, sTable[0], sCount * AURORA_SCT_WORDS);
	aurora_write_reg(AURORA_SPRITE_ADDRESS, AURORA_SPRITE_TABLE(BANK_ART, TABLE_FIRST, sCount));
	aurora_write_reg(AURORA_SPRITE_CONTROL, AURORA_SPRITE_START(TABLE_FIRST, sCount));
	viewWaitIrq(AURORA_IRQ_SPRITE_DONE);
	sCount = 0;
}
