//--------------------------------------------------------------------------------------------------
// File		: draw_sup.c
// Desc		: HuC6270 で描く
//			: 手前から、スプライト（猫、魚）、HuC6270 の BG（字）、KING の BG1（雲）、BG0（景色）
//			: KING の BG は、どちらも外部ブロック（8x8 のタイル）の16色
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "art.h"
#include "draw.h"

// HuC6261 のパレットの分け方
#define	PALETTE_TEXT		(0)			// 字
#define	PALETTE_KING		(128)		// 景色と雲。KING の BG の、パレットの番号 × 16 を足した所
#define	PALETTE_SPRITE		(256)

// KING の BG の、パレットの番号
#define	KING_PALETTE_SKY	(0)			// 0〜7。空の段ごとに1つ
#define	KING_PALETTE_CLOUD	(7)			// 空の最後の段と一緒に使う（色が重ならない）
#define	CLOUD_COLOR			(14)		// 雲の色の番号（14 と 15）

// HuC6270 の VRAM（ワード）
#define	VRAM_BAT			(0x0000)	// 32 × 32
#define	VRAM_SAT			(0x0400)
#define	VRAM_FONT			(0x1000)
#define	VRAM_CAT			(0x2000)
#define	VRAM_FISH			(0x2400)
#define	VRAM_HEART			(0x2440)
#define	VRAM_FONT_TILE		(VRAM_FONT >> 4)

// KRAM（ワード）
#define	KRAM_SCENE			(0x0000)	// BG0 の BAT。32 × 32
#define	KRAM_CLOUD			(0x0400)	// BG1 の BAT
#define	KRAM_TILE			(0x0800)	// タイルの絵。BG0 と BG1 で共用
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

#define	TILE_DOTS			(8)
#define	TILE_WORDS			(16)
#define	MAP_SIZE			(32)
#define	CLOUD_SPEED			(3)			// 雲が1ドット動くまでのフレーム数、2の何乗か
#define	FISH_FLIP			(3)			// 魚が向きを変えるまでのフレーム数、2の何乗か

#define	CATCH_RISE			(2)			// 取った魚が1フレームで上がるドット数
#define	CATCH_BLINK			(1)			// 取った魚が点滅する間隔、2の何乗か

#define	COLOR_TEXT			(NT_COLOR(250, 8, 8))
#define	COLOR_SHADOW		(NT_COLOR(20, 9, 8))

static unsigned short sSat[SPRITE_MAX][SPRITE_WORDS];	// これから出すスプライトの表
static int sSpriteCount;
static int sFrame;
static volatile int sVblank;							// 帰線期間が来た回数

// KING の BG が、8ドットを出す間に KRAM を読む順番
static const unsigned short sMicro[] = {
	// バンク0。BG0 と BG1 のタイルを、交互に読む
	KING_BG_READ_BAT(0), KING_BG_READ_BAT(1),
	KING_BG_READ_BLOCK(0, 0), KING_BG_READ_BLOCK(0, 1),
	KING_BG_READ_BLOCK(1, 0), KING_BG_READ_BLOCK(1, 1),
	KING_BG_READ_NONE, KING_BG_READ_NONE,
	// バンク1 は使わない
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
};

static void OnVblank(void);
static void InitSup(void);
static void InitKing(void);
static void InitNt(void);
static void LoadFont(void);
static void LoadSprite(int address, const char *dots, int width);
static void LoadTile(int no, const char *dots, int colorBase);
static int FindTile(char name);
static void LoadScene(void);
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
	LoadFont();
	drawTextClear();
	sup_fill_vram(0, VRAM_SAT, 0, SPRITE_MAX * SPRITE_WORDS);

	// スプライトの表は、毎フレーム、自動で読ませる
	sup_write_reg(0, SUP_DMA_CONTROL, SUP_DMA_SPRITE_REPEAT);
	sup_write_reg(0, SUP_SPRITE_TABLE, VRAM_SAT);
}
//--------------------------------------------------------------------------------------------------
// InitKing
// Desc		: KING の BG を決める。BG0 が景色、BG1 が雲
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

	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_BLOCK_16COLOR) | KING_BG_PLANE(1, KING_BG_BLOCK_16COLOR));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ORDER(0, 1) | KING_BG_ORDER(1, 2));
	king_write_reg(KING_BG_WRAP, 0x0003);
	king_write_reg(KING_BG_BAT0, KRAM_UNIT(KRAM_SCENE));
	king_write_reg(KING_BG_SUB_BAT0, KRAM_UNIT(KRAM_SCENE));
	king_write_reg(KING_BG_BAT1, KRAM_UNIT(KRAM_CLOUD));
	king_write_reg(KING_BG_CG0, KRAM_UNIT(KRAM_TILE));
	king_write_reg(KING_BG_SUB_CG0, KRAM_UNIT(KRAM_TILE));
	king_write_reg(KING_BG_CG1, KRAM_UNIT(KRAM_TILE));
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(8, 8) | KING_BG_SUB_SIZE(8, 8));
	king_write_reg(KING_BG_SIZE1, KING_BG_SIZE(8, 8));
	king_write_reg(KING_BG_SCROLL_X0, 0);
	king_write_reg(KING_BG_SCROLL_Y0, 0);
	king_write_reg(KING_BG_SCROLL_X1, 0);
	king_write_reg(KING_BG_SCROLL_Y1, 0);
	LoadScene();
}
//--------------------------------------------------------------------------------------------------
// InitNt
// Desc		: HuC6261 を決める。パレットと、面の重なり。表示はまだしない
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitNt(void)
{
	// 最初の色（0番）は、どの面も透明なところに出る。0 は黒ではなく緑なので、黒を入れておく
	static const unsigned short sText[] = { NT_COLOR(0, 8, 8), COLOR_TEXT, COLOR_SHADOW };
	int i;

	nt_write_palette(PALETTE_TEXT, sText, 3);
	for (i = 0; i < ART_PALETTE_COUNT; i++) {
		nt_write_palette(PALETTE_SPRITE + i * 16, gArtSpritePalette[i], 16);
	}
	for (i = 0; i < ART_SKY_COUNT - 1; i++) {
		// 色1 がこの段の空、色2 が次の段の空、色3 から先は共通
		nt_write_palette(PALETTE_KING + i * 16 + 1, &gArtSky[i], 2);
		nt_write_palette(PALETTE_KING + i * 16 + 3, gArtSceneColor, ART_COLOR_COUNT);
	}
	nt_write_palette(PALETTE_KING + KING_PALETTE_CLOUD * 16 + CLOUD_COLOR, gArtCloudColor, 2);

	nt_write_reg(NT_PALETTE_BASE0, NT_PALETTE_BASE(PALETTE_TEXT, PALETTE_SPRITE));
	nt_write_reg(NT_PALETTE_BASE1, NT_PALETTE_BASE(PALETTE_KING, PALETTE_KING));
	nt_write_reg(NT_PRIORITY0, NT_PRIORITY_SUP(6, 7, 0));
	nt_write_reg(NT_PRIORITY1, NT_PRIORITY_KING(4, 5, 1, 2));
	nt_write_reg(NT_BLEND, 0);
}
//--------------------------------------------------------------------------------------------------
// LoadFont
// Desc		: 字を、HuC6270 のタイルにする。色1 が字、色2 が右下の影
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadFont(void)
{
	unsigned short tile[TILE_WORDS];
	int text;
	int above;
	int shadow;
	int i;
	int y;

	for (i = 0; i < ART_FONT_COUNT; i++) {
		for (y = 0; y < TILE_WORDS; y++) {
			tile[y] = 0;
		}
		above = 0;
		for (y = 0; y < TILE_DOTS; y++) {
			text = (y < 7) ? (gArtFont[i][y] << 2) : 0;		// 5ドットの字を、左から2ドット目に置く
			shadow = (above >> 1) & ~text;
			tile[y] = text | (shadow << 8);					// 下位バイトが色1、上位バイトが色2
			above = text;
		}
		sup_write_vram(0, VRAM_FONT + i * TILE_WORDS, tile, TILE_WORDS);
	}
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
// LoadTile
// Desc		: 絵を、KING の16色のタイルにする。1ワードに4ドット、左から順
// Param	: タイルの番号
//			: 絵
//			: 色の番号に足す数。透明には足さない
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadTile(int no, const char *dots, int colorBase)
{
	unsigned short tile[TILE_WORDS];
	int color;
	int i;

	for (i = 0; i < TILE_DOTS * TILE_DOTS; i++) {
		color = artDot(dots[i]);
		if (color != 0) {
			color += colorBase;
		}
		tile[i >> 2] = (tile[i >> 2] << 4) | color;
	}
	king_write_kram(KING_KRAM_ADDRESS(0, KRAM_TILE + no * TILE_WORDS, 1), tile, TILE_WORDS);
}
//--------------------------------------------------------------------------------------------------
// FindTile
// Desc		: 景色の文字から、タイルの番号を探す
// Param	: 文字
// Return	: 番号。0 は透明のタイル
//--------------------------------------------------------------------------------------------------
static int FindTile(char name)
{
	int i;

	for (i = 0; gArtTiles[i].dots != 0; i++) {
		if (gArtTiles[i].name == name) {
			return (i + 1);
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// LoadScene
// Desc		: 景色と雲を、KRAM に置く。雲のタイルは、名前が A〜N
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadScene(void)
{
	unsigned short scene[MAP_SIZE];
	unsigned short cloud[MAP_SIZE];
	char name;
	int i;
	int x;
	int y;

	king_fill_kram(KING_KRAM_ADDRESS(0, KRAM_TILE, 1), 0, TILE_WORDS);
	for (i = 0; gArtTiles[i].dots != 0; i++) {
		name = gArtTiles[i].name;
		LoadTile(i + 1, gArtTiles[i].dots, ((name >= 'A') && (name <= 'N')) ? (CLOUD_COLOR - 1) : 0);
	}

	king_fill_kram(KING_KRAM_ADDRESS(0, KRAM_SCENE, 1), 0, MAP_SIZE * MAP_SIZE);
	king_fill_kram(KING_KRAM_ADDRESS(0, KRAM_CLOUD, 1), 0, MAP_SIZE * MAP_SIZE);
	for (y = 0; y < ART_SCENE_H; y++) {
		for (x = 0; x < ART_SCENE_W; x++) {
			scene[x] = KING_BG_TILE(KING_PALETTE_SKY + gArtSceneSky[y], FindTile(gArtScene[y][x]));
			name = gArtCloud[y][x];
			cloud[x] = (name == ' ') ? 0 : KING_BG_TILE(KING_PALETTE_CLOUD, FindTile(name));
		}
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_SCENE + y * MAP_SIZE, 1), scene, MAP_SIZE);
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_CLOUD + y * MAP_SIZE, 1), cloud, MAP_SIZE);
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
	sprite[3] = attribute | SPRITE_FRONT;
	sSpriteCount++;
}
//--------------------------------------------------------------------------------------------------
// drawInit
// Desc		: 画面を使えるようにして、景色を出す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawInit(void)
{
	int i;

	sSpriteCount = 0;
	sFrame = 0;
	sVblank = 0;

	nt_write_reg(NT_CONTROL, 0);			// 準備ができるまで、何も出さない
	InitSup();
	InitKing();
	InitNt();
	for (i = 0; i < ART_CAT_COUNT; i++) {
		LoadSprite(VRAM_CAT + i * SPRITE_PATTERN * 4, gArtCat[i], ART_CAT_SIZE);
	}
	LoadSprite(VRAM_FISH, gArtFish, ART_ITEM_SIZE);
	LoadSprite(VRAM_HEART, gArtHeart, ART_ITEM_SIZE);

	irq_set_handler(IRQ_LEVEL_SUP0, OnVblank);
	irq_set_level(IRQ_LEVEL_MIN);
	irq_write_reg(IRQ_MASK, IRQ_ALL & ~IRQ_SUP0);
	irq_enable();

	sup_write_reg(0, SUP_CONTROL, SUP_STEP_1 | SUP_SHOW_BG | SUP_SHOW_SPRITE | SUP_IRQ_VBLANK);
	drawUpdate();
	nt_write_reg(NT_CONTROL, NT_LINE_263 | NT_DOT_5MHZ | NT_SHOW_BG | NT_SHOW_SPRITE | NT_SHOW_KING0 | NT_SHOW_KING1);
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
	AddSprite(x, y, VRAM_CAT + pose * SPRITE_PATTERN * 4, ART_PALETTE_CAT | SPRITE_32X32 | (isLeft ? SPRITE_FLIP_X : 0));
}
//--------------------------------------------------------------------------------------------------
// drawFish
// Desc		: 魚を描く。HuC6270 は回せないので、ときどき左右の向きを変える
// Param	: X
//			: Y
//			: DRAW_FISH*
//			: 出てからのフレーム数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawFish(int x, int y, int kind, int time)
{
	AddSprite(x, y, VRAM_FISH, ((kind == DRAW_FISH_GOLD) ? ART_PALETTE_GOLD : ART_PALETTE_FISH) | (((time >> FISH_FLIP) & 1) ? SPRITE_FLIP_X : 0));
}
//--------------------------------------------------------------------------------------------------
// drawCatch
// Desc		: 取った魚を描く。点滅しながら上がる
// Param	: X
//			: Y
//			: DRAW_FISH*
//			: 取ってからのフレーム数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawCatch(int x, int y, int kind, int time)
{
	if (((time >> CATCH_BLINK) & 1) == 0) {
		drawFish(x, y - time * CATCH_RISE, kind, 0);
	}
}
//--------------------------------------------------------------------------------------------------
// drawHeart
// Desc		: ハートを描く
// Param	: X
//			: Y
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawHeart(int x, int y)
{
	AddSprite(x, y, VRAM_HEART, ART_PALETTE_HEART);
}
//--------------------------------------------------------------------------------------------------
// drawText
// Desc		: 字を書く。消すまで残る
// Param	: X（文字の数）
//			: Y
//			: 字（0x20〜0x5F）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawText(int x, int y, const char *text)
{
	unsigned short tile[DRAW_TEXT_W];
	int count;

	for (count = 0; (text[count] != 0) && (x + count < DRAW_TEXT_W); count++) {
		tile[count] = SUP_TILE(0, VRAM_FONT_TILE + text[count] - ART_FONT_FIRST);
	}
	sup_write_vram(0, VRAM_BAT + y * MAP_SIZE + x, tile, count);
}
//--------------------------------------------------------------------------------------------------
// drawTextClear
// Desc		: 字を全部消す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawTextClear(void)
{
	sup_fill_vram(0, VRAM_BAT, SUP_TILE(0, VRAM_FONT_TILE), MAP_SIZE * MAP_SIZE);
}
//--------------------------------------------------------------------------------------------------
// drawUpdate
// Desc		: 次の垂直帰線期間まで待って、スプライトの表を送り、雲を動かす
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
	sup_write_vram(0, VRAM_SAT, sSat[0], SPRITE_MAX * SPRITE_WORDS);
	sFrame++;
	king_write_reg(KING_BG_SCROLL_X1, sFrame >> CLOUD_SPEED);
	sSpriteCount = 0;
}
