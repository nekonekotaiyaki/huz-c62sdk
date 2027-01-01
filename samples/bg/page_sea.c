//--------------------------------------------------------------------------------------------------
// File		: page_sea.c
// Desc		: 1ページ目。ラスター多重スクロール
//			: 使うのは、KING の BG0 の1枚だけ。横の帯に切って、別々の速さで流す
//			: 水面の絵はない。上の景色を、下から上へ読んで、暗い色にして、波の分だけ横にずらす
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>
#include <huz/nt.h>
#include "file.h"
#include "pad.h"
#include "page.h"
#include "raster.h"
#include "screen.h"

// KRAM（ワード）
#define	KRAM_BAT			(0x0000)
#define	KRAM_CG				(0x0800)
#define	KRAM_UNIT(address)	((address) >> 10)	// BAT と CG のレジスタは、1024 ワード単位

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

// sin を 127 倍したもの。1周が 64
static const signed char sSin[] = {
	0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126,
	127, 126, 125, 122, 117, 112, 106, 98, 90, 81, 71, 60, 49, 37, 25, 12,
	0, -12, -25, -37, -49, -60, -71, -81, -90, -98, -106, -112, -117, -122, -125, -126,
	-127, -126, -125, -122, -117, -112, -106, -98, -90, -81, -71, -60, -49, -37, -25, -12,
};

static int sScroll;					// 線路が進んだ量（/256 ドット）
static int sSpeed;
static int sWave;
static int sFrame;
static int sIsPlain;				// 0 以外なら、元の絵をそのまま見せる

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
// Desc		: 絵を送って、BG0 を 512 × 256 の 16色のタイルにする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void seaInit(void)
{
	static const unsigned short micro[] = {
		KING_BG_READ_BAT(0), KING_BG_READ_NONE, KING_BG_READ_BLOCK(0, 0), KING_BG_READ_BLOCK(0, 1),
	};
	int i;

	fileMapToKing(gSeaMap, KRAM_BAT, 0);
	filePictureToKing(gSeaKcg, KRAM_CG);
	fileClut(gSeaClut, 0);
	fileClut(gSeaClut, 1);

	king_write_reg(KING_BG_PROGRAM_CONTROL, 0);
	king_write_reg(KING_BG_PROGRAM_ADDRESS, 0);
	for (i = 0; i < 16; i++) {
		king_write_reg(KING_BG_PROGRAM_DATA, (i < 4) ? micro[i] : KING_BG_READ_NONE);
	}
	king_write_reg(KING_BG_PROGRAM_CONTROL, KING_BG_PROGRAM_RUN);
	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_BLOCK_16COLOR));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ORDER(0, 1));
	king_write_reg(KING_BG_WRAP, 1);
	king_write_reg(KING_BG_BAT0, KRAM_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_CG0, KRAM_UNIT(KRAM_CG));
	king_write_reg(KING_BG_SUB_BAT0, KRAM_UNIT(KRAM_BAT));		// 端の外は、同じ絵をくり返す
	king_write_reg(KING_BG_SUB_CG0, KRAM_UNIT(KRAM_CG));
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(9, 8) | KING_BG_SUB_SIZE(9, 8));

	sScroll = 0;
	sSpeed = SPEED_START;
	sWave = WAVE_START;
	sFrame = 0;
	sIsPlain = 0;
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
	sScroll += sSpeed * 256;
	sFrame++;

	rasterBegin();
	rasterLine(0);
	rasterSetNt(NT_PALETTE_BASE1, NT_PALETTE_BASE(SCREEN_PALETTE_KING, SCREEN_PALETTE_KING));
	rasterSet(KING_BG_SCROLL_Y0, 0);
	rasterSet(KING_BG_SCROLL_X0, sIsPlain ? 0 : BandX(0));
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
		x = sSin[(depth * 7 - (depth * depth >> 4) + sFrame) & 63] * (depth + 6) * sWave >> 13;
		rasterLine(line);
		if (line == SEA_TOP) {
			rasterSetNt(NT_PALETTE_BASE1, NT_PALETTE_BASE(PALETTE_WATER, PALETTE_WATER));
		}
		rasterSet(KING_BG_SCROLL_Y0, y - line);
		rasterSet(KING_BG_SCROLL_X0, BandX(FindBand(y)) + x);
	}

	// 手前の線路
	rasterLine(SEA_BOTTOM);
	rasterSetNt(NT_PALETTE_BASE1, NT_PALETTE_BASE(SCREEN_PALETTE_KING, SCREEN_PALETTE_KING));
	rasterSet(KING_BG_SCROLL_Y0, RAIL_MAP_Y - SEA_BOTTOM);
	rasterSet(KING_BG_SCROLL_X0, BandX(BAND_RAIL));
	rasterEnd();
}
