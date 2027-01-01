//--------------------------------------------------------------------------------------------------
// File		: page_sea.c
// Desc		: 1ページ目。ラスター多重スクロール
//			: 景色は、KING の BG0 の1枚だけ。横の帯に切って、別々の速さで流す
//			: 電柱は、景色の全部の帯に重なるので、別の面（BG1）にする
//			: 水面の絵はない。上の景色を、下から上へ読んで、暗い色にして、波の分だけ横にずらす
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>
#include <huz/nt.h>
#include "file.h"
#include "pad.h"
#include "page.h"
#include "plane.h"
#include "raster.h"
#include "screen.h"
#include "sine.h"

// KRAM（ワード）
#define	KRAM_BAT			(0x0000)
#define	KRAM_CG				(0x0800)
#define	KRAM_POLE_BAT		(0x8800)
#define	KRAM_POLE_CG		(0x8C00)

#define	PALETTE_WATER		(SCREEN_PALETTE_KING + 128)		// 水面の色。並びは、景色と同じ

#define	SEA_TOP				(160)				// 画面で、水面が始まる線。景色は、ここまで
#define	SEA_BOTTOM			(224)
#define	SEA_STEP			(38)				// 水面を1線下りるごとに、景色を上る線の数（/16）
#define	RAIL_MAP_Y			(160)				// 線路は、景色のすぐ下に描いてある

#define	SPEED_MAX			(8)
#define	SPEED_START			(2)
#define	WAVE_MAX			(8)
#define	WAVE_START			(4)

// 帯。速さは、線路を 1024 としたときの値。遠いほど遅い。0 は、太陽のあるところ
typedef struct _BAND {
	short top;
	short speed;
} BAND;
static const BAND sBands[] = { { 0, 52 }, { 40, 0 }, { 88, 20 }, { 104, 64 }, { 128, 144 }, { 144, 288 }, { RAIL_MAP_Y, 1024 } };
#define	BAND_COUNT			(sizeof(sBands) / sizeof(sBands[0]))
#define	BAND_RAIL			(BAND_COUNT - 1)
#define	SPEED_POLE			(2560)			// 電柱は、線路よりも手前

static int sScroll;					// 線路が進んだ量（/256 ドット）
static int sSpeed;
static int sWave;
static int sFrame;
static int sIsPlain;				// 0 以外なら、元の絵をそのまま見せる
static int sIsPole;

static int BandX(int band);
static int FindBand(int y);

//--------------------------------------------------------------------------------------------------
// BandX
// Desc		: 帯の、今の横の位置
// Param	: 帯
// Return	: ドット
//--------------------------------------------------------------------------------------------------
static int BandX(int band)
{
	return ((sScroll >> 8) * sBands[band].speed >> 10);
}
//--------------------------------------------------------------------------------------------------
// FindBand
// Desc		: 景色の線が、どの帯に入っているか
// Param	: 景色の線
// Return	: 帯
//--------------------------------------------------------------------------------------------------
static int FindBand(int y)
{
	int i;

	for (i = BAND_RAIL - 1; sBands[i].top > y; i--) {
		;
	}
	return (i);
}
//--------------------------------------------------------------------------------------------------
// seaInit
// Desc		: 絵を送って、BG0 を 512 × 256、BG1 を 256 × 256 の、16色のタイルにする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void seaInit(void)
{
	// 8ドットごとに、面ごとに BAT を1回と、16色なので CG を2回読む。CG は、BAT の2つ以上あとで読む
	// バンク0 だけで、2面ぶんが入る。あと2回とバンク1 が余っているので、面はまだ増やせる
	static const unsigned short program[PLANE_PROGRAM] = {
		KING_BG_READ_BAT(0), KING_BG_READ_BAT(1), KING_BG_READ_BLOCK(0, 0), KING_BG_READ_BLOCK(0, 1),
		KING_BG_READ_BLOCK(1, 0), KING_BG_READ_BLOCK(1, 1), KING_BG_READ_NONE, KING_BG_READ_NONE,
		KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
		KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	};

	fileMapToKing(gSeaMap, KRAM_BAT, 0);
	filePictureToKing(gSeaKcg, KRAM_CG);
	fileClut(gSeaClut, 0);
	fileClut(gSeaClut, 1);
	fileMapToKing(gPoleMap, KRAM_POLE_BAT, 0);
	filePictureToKing(gPoleKcg, KRAM_POLE_CG);
	fileClut(gSeaClut, 2);

	planeProgram(program);
	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_BLOCK_16COLOR) | KING_BG_PLANE(1, KING_BG_BLOCK_16COLOR));
	king_write_reg(KING_BG_WRAP, 3);							// どちらの面も、端の外は、同じ絵をくり返す
	king_write_reg(KING_BG_BAT0, PLANE_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_CG0, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_SUB_BAT0, PLANE_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_SUB_CG0, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_BAT1, PLANE_UNIT(KRAM_POLE_BAT));
	king_write_reg(KING_BG_CG1, PLANE_UNIT(KRAM_POLE_CG));
	king_write_reg(KING_BG_SIZE1, KING_BG_SIZE(8, 8));
	king_write_reg(KING_BG_SCROLL_Y1, 0);
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(9, 8) | KING_BG_SUB_SIZE(9, 8));

	sScroll = 0;
	sSpeed = SPEED_START;
	sWave = WAVE_START;
	sFrame = 0;
	sIsPlain = 0;
	sIsPole = 1;
	screenSetPlanes(NT_SHOW_KING0 | NT_SHOW_KING1);
}
//--------------------------------------------------------------------------------------------------
// seaUpdate
// Desc		: パッドを見て、次の画面の表を作る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void seaUpdate(void)
{
	int line;
	int depth;
	int y;
	int x;
	int i;

	if (((padTrigger() & KPORT_PAD_RIGHT) != 0) && (sSpeed < SPEED_MAX)) {
		sSpeed++;
	}
	if (((padTrigger() & KPORT_PAD_LEFT) != 0) && (sSpeed > -SPEED_MAX)) {
		sSpeed--;
	}
	if (((padTrigger() & KPORT_PAD_UP) != 0) && (sWave < WAVE_MAX)) {
		sWave++;
	}
	if (((padTrigger() & KPORT_PAD_DOWN) != 0) && (sWave > 0)) {
		sWave--;
	}
	if ((padTrigger() & KPORT_PAD_3) != 0) {
		sIsPlain = !sIsPlain;
	}
	if ((padTrigger() & KPORT_PAD_4) != 0) {
		sIsPole = !sIsPole;
	}
	sScroll += sSpeed * 256;
	sFrame++;

	rasterBegin();
	rasterLine(0);
	rasterSetNt(NT_PALETTE_BASE1, NT_PALETTE_BASE(SCREEN_PALETTE_KING, SCREEN_PALETTE_KING1));
	rasterSet(KING_BG_SCROLL_Y0, 0);
	rasterSet(KING_BG_SCROLL_X0, sIsPlain ? 0 : BandX(0));
	rasterSet(KING_BG_SCROLL_X1, (sScroll >> 8) * SPEED_POLE >> 10);		// 電柱は、上から下まで同じ速さ
	rasterSet(KING_BG_PRIORITY, KING_BG_ORDER(0, 1) | ((sIsPole && !sIsPlain) ? KING_BG_ORDER(1, 2) : 0));
	if (sIsPlain) {
		rasterEnd();
		return;
	}

	// 景色。帯の始まりで、横の位置を変えるだけ
	for (i = 1; i < BAND_RAIL; i++) {
		rasterLine(sBands[i].top);
		rasterSet(KING_BG_SCROLL_X0, BandX(i));
	}

	// 水面。1線ごとに、景色のどの線を出すかと、横の位置を決める。手前ほど、波を大きくする
	for (line = SEA_TOP; line < SEA_BOTTOM; line++) {
		depth = line - SEA_TOP;
		y = SEA_TOP - 1 - (depth * SEA_STEP >> 4);
		x = sineGet((depth * 7 - (depth * depth >> 4) + sFrame) * 16) * (depth + 6) * sWave >> 18;
		rasterLine(line);
		if (line == SEA_TOP) {
			rasterSetNt(NT_PALETTE_BASE1, NT_PALETTE_BASE(PALETTE_WATER, SCREEN_PALETTE_KING1));
		}
		rasterSet(KING_BG_SCROLL_Y0, y - line);
		rasterSet(KING_BG_SCROLL_X0, BandX(FindBand(y)) + x);
	}

	// 手前の線路
	rasterLine(SEA_BOTTOM);
	rasterSetNt(NT_PALETTE_BASE1, NT_PALETTE_BASE(SCREEN_PALETTE_KING, SCREEN_PALETTE_KING1));
	rasterSet(KING_BG_SCROLL_Y0, RAIL_MAP_Y - SEA_BOTTOM);
	rasterSet(KING_BG_SCROLL_X0, BandX(BAND_RAIL));
	rasterEnd();
}
