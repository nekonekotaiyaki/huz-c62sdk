//--------------------------------------------------------------------------------------------------
// File		: page_water.c
// Desc		: 5ページ目。水に沈む町
//			: セロファンを2つ重ねる。1つは、2個目の HuC6270 に描いた水面と光の筋。奥の KING の町に、足して明るくする
//			: もう1つは、HuC6261 の固定色。絵のない1色の面を、一番手前にかけて、水面から下の全部（スプライトも）を水の色にする
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "file.h"
#include "pad.h"
#include "page.h"
#include "plane.h"
#include "raster.h"
#include "screen.h"
#include "sine.h"

// KRAM（ワード）
#define	KRAM_TOWN_BAT		(0x0000)			// どちらも 64 × 32
#define	KRAM_TOWN_CG		(0x0800)
#define	KRAM_FAR_BAT		(0x8800)
#define	KRAM_FAR_CG			(0x9000)
#define	PALETTE_TOWN		(SCREEN_PALETTE_KING)
#define	PALETTE_FAR			(SCREEN_PALETTE_KING + 128)

// 2個目の HuC6270 の VRAM（ワード）
#define	WATER_CHIP			(1)
#define	VRAM_BAT			(0x0000)			// 64 × 64
#define	VRAM_CG				(0x1000)
#define	TILE_WORDS			(16)
#define	WATER_MAP_Y			(128)				// 水面が描いてある行

#define	LINE_COUNT			(240)
#define	SCREEN_WIDTH		(256)
#define	WORLD_WIDTH			(512)				// 町は、横にくり返す

// 水位。水面の線
#define	LEVEL_TOP			(92)
#define	LEVEL_BOTTOM		(206)
#define	LEVEL_START			(178)
#define	LEVEL_SPEED			(224)				// /256 線
#define	SAND_LINE			(234)				// 海の底

// 水面から数えた線
#define	WAVE_START			(-7)				// 波の絵の上の端
#define	TINT_START			(2)					// ここから、水の色をかける
#define	WAVE_END			(6)					// ここから、光の筋
#define	TINT_STEP			(4)					// 水の色を変える間隔
#define	RATE_STEP			(28)				// 水の色の濃さを変える間隔
#define	RATE_COUNT			(4)

// セロファンの組。HuC6261 の決まりで、固定色を手前に置くときは、1番が使われる
#define	SET_TINT			(1)
#define	SET_WATER			(2)
#define	BLEND_AIR			NT_BLEND_BG(SET_WATER)
#define	BLEND_SEA			(NT_BLEND_BG(SET_WATER) | NT_BLEND_FIXED | NT_BLEND_FRONT)

// 字の行。字も HuC6270 の BG なので、透けないように、ここだけセロファンを切る
#define	TEXT_TOP			(8)
#define	TEXT_TOP_END		(40)
#define	TEXT_BOTTOM			(224)

// ボート。速さは、1ドットを 256 とする
#define	BOAT_X				(SCREEN_WIDTH / 2)
#define	BOAT_SPEED			(512)
#define	BOAT_POWER			(24)

#define	FISH_COUNT			(8)
#define	BUBBLE_COUNT		(4)

// スプライト。番号は、swim.ssg の 16x16 の並び
#define	SPRITE_MAX			(32)
#define	SPRITE_LEFT			(32)
#define	SPRITE_TOP			(64)
#define	SPRITE_FRONT		(0x0080)
#define	SPRITE_FLIP_X		(0x0800)
#define	SIZE_16X16			(0x0000)
#define	SIZE_16X32			(0x1000)
#define	SIZE_32X32			(0x1100)
#define	PICTURE_BOAT		(0)					// 32 × 32 が2枚
#define	PICTURE_BOAT_NEXT	(16)
#define	PICTURE_KID			(36)
#define	PICTURE_CAT			(37)				// 次の絵は、目を閉じている。番号は 2 つ先
#define	PICTURE_TURTLE		(4)
#define	PICTURE_TURTLE_NEXT	(20)
#define	PALETTE(no)			(SCREEN_SPRITE_PALETTE + (no))
static const unsigned char sFishPictures[2][2] = { { 32, 33 }, { 48, 49 } };
static const unsigned char sBubblePictures[2] = { 34, 35 };

// 水の色。深さ 4 線ごと
#define	TINT_COUNT			(38)
static const unsigned short sTints[TINT_COUNT] = {
	0xAD95, 0xA994, 0xA494, 0xA0A4, 0x9BA4, 0x98A4, 0x93A4, 0x8FA4,
	0x8BA4, 0x86A4, 0x82A4, 0x7DA4, 0x79A4, 0x74A5, 0x70B5, 0x6CB5,
	0x67B5, 0x64B5, 0x60B5, 0x5CB5, 0x58B5, 0x54B5, 0x51B5, 0x4DB5,
	0x4AB5, 0x47B6, 0x44B6, 0x41A6, 0x3EA6, 0x3BA6, 0x38A6, 0x35A6,
	0x32A6, 0x30A6, 0x2EA6, 0x2BA6, 0x29A6, 0x27A7,
};
// 水の色の濃さ（/8）。深いほど濃い
static const unsigned char sRates[RATE_COUNT] = { 2, 3, 4, 5 };

typedef struct _FISH {
	int x;							// /256 ドット
	int speed;						// 負なら、左へ泳ぐ
	int depth;						// 水面から底までの、どのあたりか（/256）
	int kind;
} FISH;

typedef struct _BUBBLE {
	int x;
	int y;
} BUBBLE;

static FISH sFish[FISH_COUNT];
static FISH sTurtle;
static BUBBLE sBubbles[BUBBLE_COUNT];
static int sCamera;					// 町を見ている場所（/256 ドット）
static int sSpeed;
static int sIsLeft;
static int sLevel;					// /256 線
static int sSurface;				// 波で上下する、今の水面
static int sOldSurface;
static int sOldCamera;
static int sFloor;					// 泳げる底。字が出ているときは、字の上まで
static int sIsTint;
static int sIsLight;
static int sFrame;
static unsigned int sRandom;
static unsigned short sSprites[SPRITE_MAX][4];
static int sSpriteCount;
static int sLineNo;					// 表を作っているところの線
static int sIsLineOpen;				// その線を、もう表に足したか

static int Random(int count);
static void Row(void);
static void NeedLine(void);
static void Change(int reg, int value, int *last);
static void ChangeNt(int reg, int value, int *last);
static void MakeView(void);
static void AddSprite(int x, int y, int picture, int attribute);
static void AddBoat(void);
static void AddSwimmer(FISH *fish, int size, int picture, int attribute);
static void AddBubbles(void);
static void MakeSprites(void);

//--------------------------------------------------------------------------------------------------
// Random
// Desc		: 乱数
// Param	: いくつのうちから選ぶか
// Return	: 0〜（数 - 1）
//--------------------------------------------------------------------------------------------------
static int Random(int count)
{
	sRandom = sRandom * 1103515245 + 12345;
	return ((int)((sRandom >> 16) & 0x7FFF) % count);
}
//--------------------------------------------------------------------------------------------------
// Row
// Desc		: ボートと水位を動かす
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Row(void)
{
	if ((padNow() & KPORT_PAD_RIGHT) != 0) {
		sSpeed += BOAT_POWER;
		sIsLeft = 0;
	}
	else if ((padNow() & KPORT_PAD_LEFT) != 0) {
		sSpeed -= BOAT_POWER;
		sIsLeft = 1;
	}
	else {
		sSpeed -= sSpeed / 32;
		sSpeed = ((sSpeed > -8) && (sSpeed < 8)) ? 0 : sSpeed;
	}
	sSpeed = (sSpeed > BOAT_SPEED) ? BOAT_SPEED : ((sSpeed < -BOAT_SPEED) ? -BOAT_SPEED : sSpeed);
	sCamera += sSpeed;

	if (((padNow() & KPORT_PAD_UP) != 0) && (sLevel > LEVEL_TOP * 256)) {
		sLevel -= LEVEL_SPEED;
	}
	if (((padNow() & KPORT_PAD_DOWN) != 0) && (sLevel < LEVEL_BOTTOM * 256)) {
		sLevel += LEVEL_SPEED;
	}
	sSurface = (sLevel + sineGet(sFrame * 9) * 2 / (SINE_ONE / 256)) >> 8;

	if ((padTrigger() & KPORT_PAD_3) != 0) {
		sIsTint = !sIsTint;
	}
	if ((padTrigger() & KPORT_PAD_4) != 0) {
		sIsLight = !sIsLight;
		sup_write_reg(WATER_CHIP, SUP_CONTROL, SUP_STEP_1 | (sIsLight ? SUP_SHOW_BG : 0));
	}
}
//--------------------------------------------------------------------------------------------------
// NeedLine
// Desc		: 今の線を、まだなら表に足す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void NeedLine(void)
{
	if (!sIsLineOpen) {
		sIsLineOpen = 1;
		rasterLine(sLineNo);
	}
}
//--------------------------------------------------------------------------------------------------
// Change
// Desc		: KING のレジスタを、前と違うときだけ、表に足す
// Param	: 番号
//			: 値
//			: 前の値。書き換える
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Change(int reg, int value, int *last)
{
	if (value != *last) {
		*last = value;
		NeedLine();
		rasterSet(reg, value);
	}
}
//--------------------------------------------------------------------------------------------------
// ChangeNt
// Desc		: HuC6261 のレジスタを、前と違うときだけ、表に足す
// Param	: 番号
//			: 値
//			: 前の値。書き換える
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ChangeNt(int reg, int value, int *last)
{
	if (value != *last) {
		*last = value;
		NeedLine();
		rasterSetNt(reg, value);
	}
}
//--------------------------------------------------------------------------------------------------
// MakeView
// Desc		: 次の画面の表を作る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeView(void)
{
	int lastTown;
	int lastFar;
	int lastBlend;
	int lastTint;
	int lastWaterA;
	int lastWaterB;
	int lastTintA;
	int lastTintB;
	int isText;
	int town;
	int distant;
	int depth;
	int wave;
	int rate;
	int blend;

	lastTown = -1;
	lastFar = -1;
	lastBlend = -1;
	lastTint = -1;
	lastWaterA = -1;
	lastWaterB = -1;
	lastTintA = -1;
	lastTintB = -1;
	isText = screenIsText();
	town = sCamera >> 8;
	distant = sCamera >> 10;					// 遠くは、4分の1の速さ

	rasterBegin();
	for (sLineNo = 0; sLineNo < LINE_COUNT; sLineNo++) {
		sIsLineOpen = 0;
		depth = sLineNo - sSurface;

		// 水の中は、ゆらゆらさせる
		wave = (depth < TINT_START) ? 0 : (sineGet(sLineNo * 21 + sFrame * 12) * 5 / (SINE_ONE * 2));
		Change(KING_BG_SCROLL_X0, (town + wave) & (WORLD_WIDTH - 1), &lastTown);
		Change(KING_BG_SCROLL_X1, (distant + wave / 2) & (WORLD_WIDTH - 1), &lastFar);

		// 水面の絵のかけ方。波は濃く。光の筋は、奥の色をそのまま残して、足すだけ
		if (depth >= WAVE_START) {
			ChangeNt(NT_BLEND2_A, (depth < WAVE_END) ? NT_BLEND_RATE(6, 6, 6) : NT_BLEND_RATE(3, 3, 3), &lastWaterA);
			ChangeNt(NT_BLEND2_B, (depth < WAVE_END) ? NT_BLEND_RATE(3, 3, 3) : NT_BLEND_RATE(8, 8, 8), &lastWaterB);
		}

		// 水の色。深いほど、暗く、濃く
		blend = BLEND_AIR;
		if ((depth >= TINT_START) && sIsTint) {
			blend = BLEND_SEA;
			rate = (depth - TINT_START) / RATE_STEP;
			rate = sRates[(rate < RATE_COUNT) ? rate : (RATE_COUNT - 1)];
			ChangeNt(NT_FIXED_COLOR, sTints[(depth - TINT_START) / TINT_STEP], &lastTint);
			ChangeNt(NT_BLEND1_A, NT_BLEND_RATE(8 - rate, 8 - rate, 8 - rate), &lastTintA);		// A は、出来上がった画面
			ChangeNt(NT_BLEND1_B, NT_BLEND_RATE(rate, rate, rate), &lastTintB);					// B は、固定色
		}
		if (isText && (((sLineNo >= TEXT_TOP) && (sLineNo < TEXT_TOP_END)) || (sLineNo >= TEXT_BOTTOM))) {
			blend = 0;
		}
		ChangeNt(NT_BLEND, blend, &lastBlend);
	}
	rasterEnd();
}
//--------------------------------------------------------------------------------------------------
// AddSprite
// Desc		: スプライトを1枚足す。先に足したものが手前。画面の外のものは、足さない
// Param	: 画面の X（左の端）
//			: 画面の Y（上の端）
//			: 絵の番号
//			: 属性
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddSprite(int x, int y, int picture, int attribute)
{
	unsigned short *sprite;

	if ((sSpriteCount >= SPRITE_MAX) || (x <= -32) || (x >= SCREEN_WIDTH) || (y <= -32) || (y >= LINE_COUNT)) {
		return;
	}
	sprite = sSprites[sSpriteCount++];
	sprite[0] = y + SPRITE_TOP;
	sprite[1] = x + SPRITE_LEFT;
	sprite[2] = (SCREEN_VRAM_SPRITE >> 5) + picture * 2;
	sprite[3] = attribute | SPRITE_FRONT;		// BG 扱いになると、水面の絵と一緒に透けてしまう
}
//--------------------------------------------------------------------------------------------------
// AddBoat
// Desc		: ボート、人、猫を足す。底が水に浸かっているのは、固定色がかかるから
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddBoat(void)
{
	int flip;
	int side;
	int y;

	y = sSurface + sineGet(sFrame * 9 + 200) * 3 / (SINE_ONE * 2);
	flip = sIsLeft ? SPRITE_FLIP_X : 0;
	side = sIsLeft ? -1 : 1;
	AddSprite(BOAT_X - 32, y - 15, sIsLeft ? PICTURE_BOAT_NEXT : PICTURE_BOAT, SIZE_32X32 | flip | PALETTE(2));
	AddSprite(BOAT_X, y - 15, sIsLeft ? PICTURE_BOAT : PICTURE_BOAT_NEXT, SIZE_32X32 | flip | PALETTE(2));
	AddSprite(BOAT_X - 8 - side * 8, y - 36, PICTURE_KID, SIZE_16X32 | flip | PALETTE(0));
	AddSprite(BOAT_X - 8 + side * 12, y - 22, PICTURE_CAT + (((sFrame % 190) < 8) ? 2 : 0), SIZE_16X16 | flip | PALETTE(1));
}
//--------------------------------------------------------------------------------------------------
// AddSwimmer
// Desc		: 泳ぐものを1匹動かして、足す。水位が下がると、水面と底の間に収まるように、下がってくる
// Param	: 魚か亀
//			: 絵の大きさ（ドット）
//			: 絵の番号
//			: 属性
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddSwimmer(FISH *fish, int size, int picture, int attribute)
{
	int x;
	int y;
	int top;
	int bottom;

	fish->x += fish->speed;
	top = sSurface + 10;
	bottom = sFloor - size;
	bottom = (bottom < top) ? top : bottom;
	y = top + ((bottom - top) * fish->depth >> 8) + sineGet(sFrame * 7 + fish->depth * 4) * 3 / SINE_ONE;
	x = (((fish->x - sCamera) >> 8) + 128) & (WORLD_WIDTH - 1);
	AddSprite(x - 128, y, picture, attribute | ((fish->speed < 0) ? SPRITE_FLIP_X : 0));
}
//--------------------------------------------------------------------------------------------------
// AddBubbles
// Desc		: 泡を足す。水面まで来たら消えて、底のどこかから、また出る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddBubbles(void)
{
	BUBBLE *bubble;
	int x;
	int i;

	for (i = 0; i < BUBBLE_COUNT; i++) {
		bubble = &sBubbles[i];
		bubble->y -= 160 + i * 40;
		if ((bubble->y >> 8) < sSurface + 4) {
			bubble->x = Random(WORLD_WIDTH);
			bubble->y = (sFloor + Random(60)) << 8;
		}
		if ((bubble->y >> 8) > sFloor - 8) {		// まだ、底の下
			continue;
		}
		x = (bubble->x - (sCamera >> 8) + sineGet(sFrame * 14 + i * 200) * 2 / SINE_ONE + 128) & (WORLD_WIDTH - 1);
		AddSprite(x - 128, (bubble->y >> 8) - 8, sBubblePictures[i & 1], PALETTE(4));
	}
}
//--------------------------------------------------------------------------------------------------
// MakeSprites
// Desc		: スプライトの表を作る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeSprites(void)
{
	int i;

	sSpriteCount = 0;
	sFloor = screenIsText() ? TEXT_BOTTOM : SAND_LINE;
	AddBoat();
	for (i = 0; i < FISH_COUNT; i++) {
		AddSwimmer(&sFish[i], 16, sFishPictures[sFish[i].kind][((sFrame + i * 3) >> 3) & 1], PALETTE(3));
	}
	AddSwimmer(&sTurtle, 32, ((sFrame >> 4) & 1) ? PICTURE_TURTLE_NEXT : PICTURE_TURTLE, SIZE_32X32 | PALETTE(4));
	AddBubbles();
	sup_write_vram(0, SCREEN_VRAM_SAT, sSprites[0], sSpriteCount * 4);
	sup_fill_vram(0, SCREEN_VRAM_SAT + sSpriteCount * 4, 0, (SPRITE_MAX - sSpriteCount) * 4);
}
//--------------------------------------------------------------------------------------------------
// waterInit
// Desc		: 町と空を KING に、水面を2個目の HuC6270 に送る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void waterInit(void)
{
	// 1ページ目と同じ。16色のタイルの面が2枚
	static const unsigned short program[PLANE_PROGRAM] = {
		KING_BG_READ_BAT(0), KING_BG_READ_BAT(1), KING_BG_READ_BLOCK(0, 0), KING_BG_READ_BLOCK(0, 1),
		KING_BG_READ_BLOCK(1, 0), KING_BG_READ_BLOCK(1, 1), KING_BG_READ_NONE, KING_BG_READ_NONE,
		KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
		KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	};
	int i;

	fileMapToKing(gTownMap, KRAM_TOWN_BAT, 0);
	filePictureToKing(gTownKcg, KRAM_TOWN_CG);
	fileMapToKing(gFarMap, KRAM_FAR_BAT, 0);
	filePictureToKing(gFarKcg, KRAM_FAR_CG);
	sup_write_reg(WATER_CHIP, SUP_MEMORY_WIDTH, SUP_BG_64X64);
	fileMapToSup(gWaterMap, WATER_CHIP, VRAM_BAT, VRAM_CG / TILE_WORDS);
	filePictureToSup(gWaterScg, WATER_CHIP, VRAM_CG);
	filePictureToSup(gSwimSsg, 0, SCREEN_VRAM_SPRITE);
	for (i = 0; i < 4; i++) {
		fileClut(gWaterClut, i);
	}

	planeProgram(program);
	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_BLOCK_16COLOR) | KING_BG_PLANE(1, KING_BG_BLOCK_16COLOR));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ORDER(0, 2) | KING_BG_ORDER(1, 1));
	king_write_reg(KING_BG_WRAP, 3);
	king_write_reg(KING_BG_BAT0, PLANE_UNIT(KRAM_TOWN_BAT));
	king_write_reg(KING_BG_CG0, PLANE_UNIT(KRAM_TOWN_CG));
	king_write_reg(KING_BG_SUB_BAT0, PLANE_UNIT(KRAM_TOWN_BAT));
	king_write_reg(KING_BG_SUB_CG0, PLANE_UNIT(KRAM_TOWN_CG));
	king_write_reg(KING_BG_BAT1, PLANE_UNIT(KRAM_FAR_BAT));
	king_write_reg(KING_BG_CG1, PLANE_UNIT(KRAM_FAR_CG));
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(9, 8) | KING_BG_SUB_SIZE(9, 8));
	king_write_reg(KING_BG_SIZE1, KING_BG_SIZE(9, 8));
	king_write_reg(KING_BG_SCROLL_Y0, 0);
	king_write_reg(KING_BG_SCROLL_Y1, 0);
	nt_write_reg(NT_PALETTE_BASE1, NT_PALETTE_BASE(PALETTE_TOWN, PALETTE_FAR));

	sRandom = 62;
	for (i = 0; i < FISH_COUNT; i++) {
		sFish[i].x = (i * 67 + Random(30)) << 8;
		sFish[i].kind = i & 1;
		sFish[i].speed = (90 + Random(120)) * ((i % 3 == 0) ? -1 : 1);
		sFish[i].depth = Random(256);
	}
	sTurtle.x = 200 << 8;
	sTurtle.speed = 70;
	sTurtle.depth = 190;
	for (i = 0; i < BUBBLE_COUNT; i++) {
		sBubbles[i].x = Random(WORLD_WIDTH);
		sBubbles[i].y = (LINE_COUNT + i * 30) << 8;
	}
	sCamera = 30 << 8;
	sSpeed = 0;
	sIsLeft = 0;
	sLevel = LEVEL_START << 8;
	sFloor = TEXT_BOTTOM;
	sSurface = LEVEL_START;
	sOldSurface = LEVEL_START;
	sOldCamera = sCamera;
	sIsTint = 1;
	sIsLight = 1;
	sFrame = 0;
	sup_write_reg(WATER_CHIP, SUP_CONTROL, SUP_STEP_1 | SUP_SHOW_BG);
	screenSetPlanes(NT_SHOW_KING0 | NT_SHOW_KING1 | NT_SHOW_SPRITE);
}
//--------------------------------------------------------------------------------------------------
// waterUpdate
// Desc		: ボートを漕いで、水位を変える
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void waterUpdate(void)
{
	// 表は次の画面から、HuC6270 のスクロールはすぐに効くので、1画面前の場所を書いて、そろえる
	sup_write_reg(WATER_CHIP, SUP_SCROLL_X, ((sOldCamera >> 9) + sFrame / 6) & (WORLD_WIDTH - 1));
	sup_write_reg(WATER_CHIP, SUP_SCROLL_Y, (WATER_MAP_Y - sOldSurface) & (WORLD_WIDTH - 1));

	sFrame++;
	Row();
	sOldSurface = sSurface;
	sOldCamera = sCamera;
	MakeView();
	MakeSprites();
}
