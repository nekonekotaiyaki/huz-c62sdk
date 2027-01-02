//--------------------------------------------------------------------------------------------------
// File		: bar.c
// Desc		: 体力の棒。HuC6270 の BG のタイルで描く。画面の真ん中から、外へ向かって延びる
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/nt.h>
#include <huz/sup.h>
#include "bar.h"
#include "screen.h"

#define	BAR_TILES			(14)
#define	BAR_DOTS			(BAR_TILES * TILE_DOTS)
#define	BAR_Y				(3)
#define	BAR_LEFT_X			(1)
#define	BAR_RIGHT_X			(17)
#define	LIFE_MAX			(100)

#define	TILE_DOTS			(8)
#define	TILE_WORDS			(16)
#define	MAP_W				(32)
#define	PALETTE				(6)				// 字のパレットの続き
#define	COLOR_LIFE			(1)
#define	COLOR_LOST			(2)
#define	COLOR_FRAME			(3)

static int sShown[2];						// 出している長さ（ドット）
static int sLost[2];						// 遅れて減る分の長さ

static void DrawTile(int no, int tile, int life, int lost);

//--------------------------------------------------------------------------------------------------
// DrawTile
// Desc		: 棒の1マスのパターンを作って送る
// Param	: 0 か 1
//			: 真ん中から何マス目か
//			: 体力のところのドット数（8 以上なら全部）
//			: 減った分を足したドット数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawTile(int no, int tile, int life, int lost)
{
	unsigned short pattern[TILE_WORDS];
	int line;
	int color;
	int bit;
	int i;

	line = 0;
	for (i = 0; i < TILE_DOTS; i++) {
		color = (i < life) ? COLOR_LIFE : ((i < lost) ? COLOR_LOST : 0);
		bit = (no == 0) ? i : (TILE_DOTS - 1 - i);		// 左の棒は、右の端が真ん中
		line |= ((color & 1) | ((color >> 1) << 8)) << bit;
	}
	for (i = 0; i < TILE_DOTS; i++) {
		pattern[i] = ((i == 0) || (i == TILE_DOTS - 1)) ? 0xFFFF : line;		// 上と下は、枠
		pattern[TILE_DOTS + i] = ((i == 0) || (i == TILE_DOTS - 1)) ? 0 : 0x00FF & ~(line | (line >> 8));	// 空いているところは、色4
	}
	sup_write_vram(SCREEN_FRONT, SCREEN_VRAM_BAR + (no * BAR_TILES + tile) * TILE_WORDS, pattern, TILE_WORDS);
}
//--------------------------------------------------------------------------------------------------
// barInit
// Desc		: 色と、画面の中の場所を決める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void barInit(void)
{
	static const unsigned short colors[5] = { 0, NT_COLOR(210, 4, 10), NT_COLOR(96, 7, 14), NT_COLOR(235, 8, 8), NT_COLOR(40, 10, 8) };
	unsigned short line[BAR_TILES];
	int no;
	int i;

	nt_write_palette(SCREEN_PALETTE_TEXT + PALETTE * 16, colors, 5);
	for (no = 0; no < 2; no++) {
		for (i = 0; i < BAR_TILES; i++) {
			line[i] = SUP_TILE(PALETTE, (SCREEN_VRAM_BAR >> 4) + no * BAR_TILES + ((no == 0) ? (BAR_TILES - 1 - i) : i));
		}
		sup_write_vram(SCREEN_FRONT, SCREEN_VRAM_MAP + BAR_Y * MAP_W + ((no == 0) ? BAR_LEFT_X : BAR_RIGHT_X), line, BAR_TILES);
	}
}
//--------------------------------------------------------------------------------------------------
// barReset
// Desc		: いっぱいに戻す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void barReset(void)
{
	int no;
	int i;

	for (no = 0; no < 2; no++) {
		sShown[no] = BAR_DOTS;
		sLost[no] = BAR_DOTS;
		for (i = 0; i < BAR_TILES; i++) {
			DrawTile(no, i, TILE_DOTS, TILE_DOTS);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// barDraw
// Desc		: 変わったマスだけを描き直す。毎フレーム呼ぶ
// Param	: 0 なら左、1 なら右
//			: 体力（0〜100）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void barDraw(int no, int life)
{
	int dots;
	int first;
	int last;
	int i;

	dots = (life * BAR_DOTS + LIFE_MAX - 1) / LIFE_MAX;
	if ((dots == sShown[no]) && (dots == sLost[no])) {
		return;
	}
	last = sLost[no];
	if (dots == sShown[no]) {
		sLost[no]--;
	}
	sShown[no] = dots;
	first = dots / TILE_DOTS;
	for (i = first; (i < BAR_TILES) && (i * TILE_DOTS <= last); i++) {
		DrawTile(no, i, dots - i * TILE_DOTS, sLost[no] - i * TILE_DOTS);
	}
}
