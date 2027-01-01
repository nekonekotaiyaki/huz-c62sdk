//--------------------------------------------------------------------------------------------------
// File		: draw.c
// Desc		: 描く
//			: 手前から、HuC6270 の BG（字と枠）、スプライト（猫、魚）、KING の BG0（景色。8x8 のタイル、16色）
//			: スプライトは、BG の透明でないところの後ろに隠れる。drawCursor だけは、手前に出す
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "art.h"
#include "draw.h"
#include "scene.h"
#include "text.h"

// KRAM（ワード）
#define	KRAM_MAP			(0x0000)	// BG0 の BAT。32 × 32
#define	KRAM_TILE			(0x0800)
#define	KRAM_UNIT(address)	((address) >> 10)	// BAT と CG のレジスタは、1024 ワード単位

// HuC6270 のスプライト
#define	SPRITE_MAX			(64)
#define	SPRITE_WORDS		(4)
#define	SPRITE_X			(32)		// 画面の左上の座標
#define	SPRITE_Y			(64)
#define	SPRITE_DOTS			(16)
#define	SPRITE_PATTERN		(64)		// 16x16 の絵のワード数
#define	SPRITE_32X32		(0x1100)
#define	SPRITE_FLIP_X		(0x0800)
#define	SPRITE_FRONT		(0x0080)	// BG より手前

#define	TILE_WORDS			(16)
#define	MAP_SIZE			(32)

#define	SHOW				(NT_LINE_263 | NT_DOT_5MHZ | NT_SHOW_BG | NT_SHOW_SPRITE | NT_SHOW_KING0)

static unsigned short sSat[SPRITE_MAX][SPRITE_WORDS];	// これから出すスプライトの表
static int sSpriteCount;
static volatile int sVblank;							// 帰線期間が来た回数

// KING の BG が、8ドットを出す間に KRAM を読む順番
static const unsigned short sMicro[] = {
	KING_BG_READ_BAT(0), KING_BG_READ_NONE, KING_BG_READ_BLOCK(0, 0), KING_BG_READ_BLOCK(0, 1),
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	// バンク1 は使わない
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
};

static void OnVblank(void);
static void InitSup(void);
static void InitKing(void);
static void InitNt(void);
static void LoadSprite(int address, const char *dots, int width);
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
	sup_fill_vram(0, DRAW_VRAM_SAT, 0, SPRITE_MAX * SPRITE_WORDS);

	// スプライトの表は、毎フレーム、自動で読ませる
	sup_write_reg(0, SUP_DMA_CONTROL, SUP_DMA_SPRITE_REPEAT);
	sup_write_reg(0, SUP_SPRITE_TABLE, DRAW_VRAM_SAT);
}
//--------------------------------------------------------------------------------------------------
// InitKing
// Desc		: KING の BG を決める。BG0 だけを使う
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitKing(void)
{
	int i;

	king_write_reg(KING_KRAM_MODE, 1);
	king_write_reg(KING_KRAM_PAGE, 0);
	king_write_reg(KING_KR_CONTROL, 0);
	king_write_reg(KING_KS_CONTROL, 0);

	king_write_reg(KING_BG_PROGRAM_CONTROL, 0);
	king_write_reg(KING_BG_PROGRAM_ADDRESS, 0);
	for (i = 0; i < sizeof(sMicro) / sizeof(sMicro[0]); i++) {
		king_write_reg(KING_BG_PROGRAM_DATA, sMicro[i]);
	}
	king_write_reg(KING_BG_PROGRAM_CONTROL, KING_BG_PROGRAM_RUN);

	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_BLOCK_16COLOR));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ORDER(0, 1));
	king_write_reg(KING_BG_WRAP, 0x0001);
	king_write_reg(KING_BG_BAT0, KRAM_UNIT(KRAM_MAP));
	king_write_reg(KING_BG_SUB_BAT0, KRAM_UNIT(KRAM_MAP));
	king_write_reg(KING_BG_CG0, KRAM_UNIT(KRAM_TILE));
	king_write_reg(KING_BG_SUB_CG0, KRAM_UNIT(KRAM_TILE));
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(8, 8) | KING_BG_SUB_SIZE(8, 8));
	king_write_reg(KING_BG_SCROLL_X0, 0);
	king_write_reg(KING_BG_SCROLL_Y0, 0);
}
//--------------------------------------------------------------------------------------------------
// InitNt
// Desc		: HuC6261 を決める。パレットと、面の重なり。表示はまだしない
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitNt(void)
{
	int i;

	for (i = 0; i < ART_PALETTE_COUNT; i++) {
		nt_write_palette(DRAW_PALETTE_SPRITE + i * 16, gArtSpritePalette[i], 16);
	}
	nt_write_reg(NT_PALETTE_BASE0, NT_PALETTE_BASE(DRAW_PALETTE_TEXT, DRAW_PALETTE_SPRITE));
	nt_write_reg(NT_PALETTE_BASE1, NT_PALETTE_BASE(DRAW_PALETTE_SCENE, DRAW_PALETTE_SCENE));
	nt_write_reg(NT_PRIORITY0, NT_PRIORITY_SUP(6, 7, 0));
	nt_write_reg(NT_PRIORITY1, NT_PRIORITY_KING(4, 3, 2, 1));
	nt_write_reg(NT_BLEND, 0);
}
//--------------------------------------------------------------------------------------------------
// LoadSprite
// Desc		: 絵を、HuC6270 のスプライトの形にする。16x16 ごとに、色の番号のビットを4枚に分ける
// Param	: VRAM のアドレス
//			: 絵
//			: 絵の幅（16 か 32。高さも同じ）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadSprite(int address, const char *dots, int width)
{
	unsigned short pattern[SPRITE_PATTERN];
	int color;
	int left;
	int top;
	int plane;
	int x;
	int y;

	for (top = 0; top < width; top += SPRITE_DOTS) {
		for (left = 0; left < width; left += SPRITE_DOTS) {
			for (y = 0; y < SPRITE_PATTERN; y++) {
				pattern[y] = 0;
			}
			for (y = 0; y < SPRITE_DOTS; y++) {
				for (x = 0; x < SPRITE_DOTS; x++) {
					color = artDot(dots[(top + y) * width + left + x]);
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
// drawInit
// Desc		: 画面を使えるようにする。まだ何も出ない。drawScene で、出る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawInit(void)
{
	int i;

	sSpriteCount = 0;
	sVblank = 0;

	nt_write_reg(NT_CONTROL, 0);
	InitSup();
	InitKing();
	InitNt();
	textInit();
	for (i = 0; i < ART_CAT_COUNT; i++) {
		LoadSprite(DRAW_VRAM_CAT + i * SPRITE_PATTERN * 4, gArtCat[i], ART_CAT_SIZE);
	}
	LoadSprite(DRAW_VRAM_FISH, gArtFish, ART_FISH_SIZE);

	irq_set_handler(IRQ_LEVEL_SUP0, OnVblank);
	irq_set_level(IRQ_LEVEL_MIN);
	irq_write_reg(IRQ_MASK, IRQ_ALL & ~IRQ_SUP0);
	irq_enable();

	sup_write_reg(0, SUP_CONTROL, SUP_STEP_1 | SUP_SHOW_BG | SUP_SHOW_SPRITE | SUP_IRQ_VBLANK);
}
//--------------------------------------------------------------------------------------------------
// drawExit
// Desc		: 何も出さない状態に戻す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawExit(void)
{
	irq_disable();
	irq_write_reg(IRQ_MASK, IRQ_ALL);
	nt_write_reg(NT_CONTROL, 0);
	sup_write_reg(0, SUP_CONTROL, 0);
	king_write_reg(KING_BG_MODE, 0);
	king_write_reg(KING_BG_PRIORITY, 0);
}
//--------------------------------------------------------------------------------------------------
// drawScene
// Desc		: 景色を入れ替える。書き換えている間は、何も出さない
// Param	: SCENE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawScene(int no)
{
	const SCENE *scene;
	unsigned short line[MAP_SIZE];
	int i;
	int k;

	scene = &gScenes[no];
	nt_write_reg(NT_CONTROL, NT_LINE_263 | NT_DOT_5MHZ);
	nt_write_palette(DRAW_PALETTE_SCENE, scene->color, SCENE_COLOR_COUNT);
	for (i = 0; i < scene->tileCount; i++) {
		// 1段の8ドット（32ビット）を、左の4ドット、右の4ドットの順に並べる
		for (k = 0; k < SCENE_TILE_LINES; k++) {
			line[k * 2] = (unsigned short)(scene->tile[i][k] >> 16);
			line[k * 2 + 1] = (unsigned short)scene->tile[i][k];
		}
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_TILE + i * TILE_WORDS, 1), line, TILE_WORDS);
	}
	for (i = 0; i < SCENE_H; i++) {
		for (k = 0; k < SCENE_W; k++) {
			line[k] = KING_BG_TILE(0, scene->map[i][k]);
		}
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_MAP + i * MAP_SIZE, 1), line, MAP_SIZE);
	}
	sSpriteCount = 0;
	drawUpdate();
	nt_write_reg(NT_CONTROL, SHOW);
}
//--------------------------------------------------------------------------------------------------
// drawCat
// Desc		: 猫を描く
// Param	: X
//			: Y
//			: ART_CAT_*
//			: 左向き
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawCat(int x, int y, int pose, int isLeft)
{
	AddSprite(x, y, DRAW_VRAM_CAT + pose * SPRITE_PATTERN * 4, ART_PALETTE_CAT | SPRITE_32X32 | (isLeft ? SPRITE_FLIP_X : 0));
}
//--------------------------------------------------------------------------------------------------
// drawFish
// Desc		: 魚を描く
// Param	: X
//			: Y
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawFish(int x, int y)
{
	AddSprite(x, y, DRAW_VRAM_FISH, ART_PALETTE_FISH);
}
//--------------------------------------------------------------------------------------------------
// drawCursor
// Desc		: 選んでいるところを指す魚を、字の枠より手前に描く。右向き
// Param	: X
//			: Y
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawCursor(int x, int y)
{
	AddSprite(x, y, DRAW_VRAM_FISH, ART_PALETTE_FISH | SPRITE_FRONT);
}
//--------------------------------------------------------------------------------------------------
// drawUpdate
// Desc		: 次の垂直帰線期間まで待って、スプライトの表を送る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawUpdate(void)
{
	int vblank;
	int i;

	// 使わなかったところは、画面の外（Y が 0）に置く
	for (i = sSpriteCount; i < SPRITE_MAX; i++) {
		sSat[i][0] = 0;
	}

	vblank = sVblank;
	while (vblank == sVblank) {
		;
	}
	sup_write_vram(0, DRAW_VRAM_SAT, sSat[0], SPRITE_MAX * SPRITE_WORDS);
	sSpriteCount = 0;
}
