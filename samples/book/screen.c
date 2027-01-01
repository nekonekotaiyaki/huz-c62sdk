//--------------------------------------------------------------------------------------------------
// File		: screen.c
// Desc		: 画面
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "art.h"
#include "screen.h"
#include "text.h"

// HuC6270 のスプライト
#define	SPRITE_MAX			(64)
#define	SPRITE_WORDS		(4)
#define	SPRITE_X			(32)		// 画面の左上の座標
#define	SPRITE_Y			(64)
#define	SPRITE_DOTS			(16)
#define	SPRITE_PATTERN		(64)		// 16x16 の絵のワード数
#define	SPRITE_32X16		(0x0100)
#define	SPRITE_FRONT		(0x0080)	// BG より手前

#define	TILE_DOTS			(8)
#define	TILE_WORDS			(16)
#define	MAP_W				(32)
#define	TILE_NO(address)	((address) >> 4)

#define	SHOW				(NT_LINE_263 | NT_DOT_5MHZ | NT_SHOW_BG | NT_SHOW_SPRITE | NT_SHOW_KING0)

static unsigned short sSat[SPRITE_MAX][SPRITE_WORDS];	// これから出すスプライトの表
static int sSpriteCount;
static volatile int sVblank;			// 帰線期間が来た回数
static int sLast;						// 前に screenWait を抜けたときの回数
static int sPage;						// 絵を出しているページ

// KING の BG が、8ドットを出す間に KRAM を読む順番。64K色の絵は、1ドットが1ワードなので、バンク0 を休みなく読む
static const unsigned short sMicro[] = {
	KING_BG_READ_DOT(0, 0), KING_BG_READ_DOT(0, 1), KING_BG_READ_DOT(0, 2), KING_BG_READ_DOT(0, 3),
	KING_BG_READ_DOT(0, 4), KING_BG_READ_DOT(0, 5), KING_BG_READ_DOT(0, 6), KING_BG_READ_DOT(0, 7),
	// バンク1 は使わない
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
};

static void OnVblank(void);
static void InitSup(void);
static void InitKing(void);
static void LoadSprite(int address, const char *const *dots, int width);
static void LoadRail(void);
static void AddSprite(int x, int y, int address, int attribute);

//--------------------------------------------------------------------------------------------------
// OnVblank
// Desc		: 垂直帰線期間の割り込み。来たことを数えるだけ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void interrupt OnVblank(void)
{
	IRQ_SAVE;

	if ((sup_read_status(0) & SUP_STATUS_VBLANK) != 0) {
		sVblank++;
	}
}
//--------------------------------------------------------------------------------------------------
// InitSup
// Desc		: HuC6270 を決める。#0 だけを使う
//			: 画面の形の値は、HuC6261 のマニュアルの 2.9（256ドット、5MHz）
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitSup(void)
{
	int chip;

	for (chip = 0; chip < 2; chip++) {
		sup_write_reg(chip, SUP_CONTROL, 0);
		sup_write_reg(chip, SUP_SCROLL_X, 0);
		sup_write_reg(chip, SUP_SCROLL_Y, 0);
		sup_write_reg(chip, SUP_MEMORY_WIDTH, SUP_BG_32X32);
		sup_write_reg(chip, SUP_H_SYNC, 0x0202);
		sup_write_reg(chip, SUP_H_DISPLAY, 0x041F);
		sup_write_reg(chip, SUP_V_SYNC, 0x1102);
		sup_write_reg(chip, SUP_V_DISPLAY, 0x00EF);
		sup_write_reg(chip, SUP_V_END, 0x0002);
		sup_write_reg(chip, SUP_DMA_CONTROL, 0);
		sup_read_status(chip);
	}

	// スプライトの表は、毎フレーム、自動で読ませる
	sup_fill_vram(0, SCREEN_VRAM_SAT, 0, SPRITE_MAX * SPRITE_WORDS);
	sup_write_reg(0, SUP_DMA_CONTROL, SUP_DMA_SPRITE_REPEAT);
	sup_write_reg(0, SUP_SPRITE_TABLE, SCREEN_VRAM_SAT);
}
//--------------------------------------------------------------------------------------------------
// InitKing
// Desc		: KING の BG を決める。BG0 を、256x256 ドット、64K色の、1枚の絵として使う
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitKing(void)
{
	int page;
	int i;

	king_write_reg(KING_KRAM_MODE, 1);
	king_write_reg(KING_KR_CONTROL, 0);
	king_write_reg(KING_KS_CONTROL, 0);
	for (page = 0; page < 2; page++) {
		king_fill_kram(KING_KRAM_ADDRESS(page, 0, 1), 0, SCREEN_W * SCREEN_H);
	}
	sPage = 0;
	king_write_reg(KING_KRAM_PAGE, 0);

	king_write_reg(KING_BG_PROGRAM_CONTROL, 0);
	king_write_reg(KING_BG_PROGRAM_ADDRESS, 0);
	for (i = 0; i < sizeof(sMicro) / sizeof(sMicro[0]); i++) {
		king_write_reg(KING_BG_PROGRAM_DATA, sMicro[i]);
	}
	king_write_reg(KING_BG_PROGRAM_CONTROL, KING_BG_PROGRAM_RUN);

	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_DOT_64K));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ORDER(0, 1));
	king_write_reg(KING_BG_WRAP, 0x0001);
	king_write_reg(KING_BG_CG0, 0);
	king_write_reg(KING_BG_SUB_CG0, 0);
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(8, 8) | KING_BG_SUB_SIZE(8, 8));
	king_write_reg(KING_BG_SCROLL_X0, 0);
	king_write_reg(KING_BG_SCROLL_Y0, 0);
}
//--------------------------------------------------------------------------------------------------
// LoadSprite
// Desc		: 絵を、HuC6270 のスプライトの形にする。16x16 ごとに、色の番号のビットを4枚に分ける
// Param	: VRAM のアドレス
//			: 絵。1文字が1ドット
//			: 絵の幅（16 の倍数。高さは 16）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadSprite(int address, const char *const *dots, int width)
{
	unsigned short pattern[SPRITE_PATTERN];
	int color;
	int left;
	int plane;
	int x;
	int y;

	for (left = 0; left < width; left += SPRITE_DOTS) {
		for (y = 0; y < SPRITE_PATTERN; y++) {
			pattern[y] = 0;
		}
		for (y = 0; y < SPRITE_DOTS; y++) {
			for (x = 0; x < SPRITE_DOTS; x++) {
				color = dots[y][left + x] - '0';
				for (plane = 0; plane < 4; plane++) {
					if ((color & (1 << plane)) != 0) {
						pattern[plane * SPRITE_DOTS + y] |= 0x8000 >> x;
					}
				}
			}
		}
		sup_write_vram(0, address, pattern, SPRITE_PATTERN);
		address += SPRITE_PATTERN;
	}
}
//--------------------------------------------------------------------------------------------------
// LoadRail
// Desc		: 線路のタイルを作る。地面の色は、字の板と同じ。上のタイルは地面だけ、下のタイルに、レールと枕木
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadRail(void)
{
	// 左から、字の色（色1）と、板の色（色2）のビット。両方立つと、枠の色（色3）
	static const unsigned char rail[TILE_DOTS] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x3C, 0x00 };
	unsigned short tile[TILE_WORDS * 2];
	int i;

	for (i = 0; i < TILE_DOTS; i++) {
		tile[i] = 0xFF00;
		tile[TILE_DOTS + i] = 0;
		tile[TILE_WORDS + i] = 0xFF00 | rail[i];
		tile[TILE_WORDS + TILE_DOTS + i] = 0;
	}
	sup_write_vram(0, SCREEN_VRAM_RAIL, tile, TILE_WORDS * 2);
}
//--------------------------------------------------------------------------------------------------
// AddSprite
// Desc		: スプライトを、表に足す
// Param	: X
//			: Y
//			: 絵の VRAM のアドレス
//			: パレットの番号と、SPRITE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddSprite(int x, int y, int address, int attribute)
{
	unsigned short *sprite;

	if (sSpriteCount >= SPRITE_MAX) {
		return;
	}
	sprite = sSat[sSpriteCount];
	sprite[0] = y + SPRITE_Y;
	sprite[1] = x + SPRITE_X;
	sprite[2] = address >> 5;
	sprite[3] = attribute;
	sSpriteCount++;
}
//--------------------------------------------------------------------------------------------------
// screenInit
// Desc		: 画面を使えるようにする。絵は、まだ黒
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenInit(void)
{
	int i;

	nt_write_reg(NT_CONTROL, 0);
	InitSup();
	InitKing();
	textInit();
	LoadRail();
	for (i = 0; i < ART_LOCO_COUNT; i++) {
		LoadSprite(SCREEN_VRAM_LOCO + i * SPRITE_PATTERN * 2, gArtLoco[i], ART_LOCO_W);
	}
	for (i = 0; i < ART_SMOKE_COUNT; i++) {
		LoadSprite(SCREEN_VRAM_SMOKE + i * SPRITE_PATTERN, gArtSmoke[i], ART_SMOKE_W);
	}
	sSpriteCount = 0;

	nt_write_palette(SCREEN_PALETTE_LOCO, gArtPalette, ART_COLOR_COUNT);
	nt_write_reg(NT_PALETTE_BASE0, NT_PALETTE_BASE(SCREEN_PALETTE_TEXT, SCREEN_PALETTE_LOCO));
	nt_write_reg(NT_PRIORITY0, NT_PRIORITY_SUP(6, 7, 0));
	nt_write_reg(NT_PRIORITY1, NT_PRIORITY_KING(4, 3, 2, 1));
	nt_write_reg(NT_BLEND, 0);

	sVblank = 0;
	sLast = 0;
	irq_set_handler(IRQ_LEVEL_SUP0, OnVblank);
	irq_set_level(IRQ_LEVEL_MIN);
	irq_write_reg(IRQ_MASK, IRQ_ALL & ~IRQ_SUP0);
	irq_enable();
	sup_write_reg(0, SUP_CONTROL, SUP_STEP_1 | SUP_SHOW_BG | SUP_SHOW_SPRITE | SUP_IRQ_VBLANK);
	screenWait();
	nt_write_reg(NT_CONTROL, SHOW);
}
//--------------------------------------------------------------------------------------------------
// screenExit
// Desc		: 何も出さない状態に戻す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenExit(void)
{
	irq_disable();
	irq_write_reg(IRQ_MASK, IRQ_ALL);
	nt_write_reg(NT_CONTROL, 0);
	sup_write_reg(0, SUP_CONTROL, 0);
	king_write_reg(KING_BG_MODE, 0);
	king_write_reg(KING_BG_PRIORITY, 0);
	king_write_reg(KING_KRAM_PAGE, 0);
}
//--------------------------------------------------------------------------------------------------
// screenWait
// Desc		: 次の垂直帰線期間まで待って、スプライトの表を送る
// Param	: なし
// Return	: 前に抜けてから、よけいに過ぎたフレームの数。0 なら、間に合っている
//--------------------------------------------------------------------------------------------------
int screenWait(void)
{
	int late;
	int i;

	// 使わなかったところは、画面の外（Y が 0）に置く
	for (i = sSpriteCount; i < SPRITE_MAX; i++) {
		sSat[i][0] = 0;
	}

	late = sVblank - sLast;
	sLast = sVblank;
	while (sVblank == sLast) {
		;
	}
	sLast = sVblank;
	sup_write_vram(0, SCREEN_VRAM_SAT, sSat[0], SPRITE_MAX * SPRITE_WORDS);
	sSpriteCount = 0;
	return (late);
}
//--------------------------------------------------------------------------------------------------
// screenRail
// Desc		: 線路を描く。高さは、2タイル
// Param	: X（タイル）
//			: Y（タイル）
//			: 幅（タイル）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenRail(int x, int y, int w)
{
	sup_fill_vram(0, SCREEN_VRAM_MAP + y * MAP_W + x, SUP_TILE(0, TILE_NO(SCREEN_VRAM_RAIL)), w);
	sup_fill_vram(0, SCREEN_VRAM_MAP + (y + 1) * MAP_W + x, SUP_TILE(0, TILE_NO(SCREEN_VRAM_RAIL) + 1), w);
}
//--------------------------------------------------------------------------------------------------
// screenLoco
// Desc		: 機関車を出す。右向き
// Param	: X
//			: Y
//			: 車輪の向き（0〜）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenLoco(int x, int y, int step)
{
	AddSprite(x, y, SCREEN_VRAM_LOCO + (step % ART_LOCO_COUNT) * SPRITE_PATTERN * 2, SPRITE_32X16 | SPRITE_FRONT);
}
//--------------------------------------------------------------------------------------------------
// screenSmoke
// Desc		: 煙を出す
// Param	: X
//			: Y
//			: 大きさ（0〜ART_SMOKE_COUNT - 1）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenSmoke(int x, int y, int size)
{
	AddSprite(x, y, SCREEN_VRAM_SMOKE + size * SPRITE_PATTERN, SPRITE_FRONT);
}
//--------------------------------------------------------------------------------------------------
// screenSendPicture
// Desc		: 絵の一部を、出していないほうのページに送る。送っている途中は、見えない
// Param	: 絵の先頭
//			: 送る最初の行
//			: 行の数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenSendPicture(const unsigned short *data, int y, int h)
{
	king_write_kram(KING_KRAM_ADDRESS(1 - sPage, y * SCREEN_W, 1), data + y * SCREEN_W, h * SCREEN_W);
}
//--------------------------------------------------------------------------------------------------
// screenFlip
// Desc		: 送っておいた絵に、入れ替える
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenFlip(void)
{
	sPage = 1 - sPage;
	king_write_reg(KING_KRAM_PAGE, (sPage != 0) ? KING_PAGE_BG : 0);
}
