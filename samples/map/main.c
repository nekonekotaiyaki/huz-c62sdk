//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: huz-ace で作ったファイルを、そのまま表示する
//			: 奥から、HuC6270 の BG（町）、スプライト（機関車）、KING の BG0（字。4色）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "file.h"
#include "pad.h"

// パレットの分け方。huz-ace の「シーン」の送り先と合わせる
#define	PALETTE_TOWN		(0)
#define	PALETTE_TEXT		(128)
#define	PALETTE_SPRITE		(256)

// シーンの中の並び。時刻ごとに、町と機関車の2本。最後に、字
#define	CLUT_TIME			(2)
#define	TIME_COUNT			(3)				// 昼、夕、夜
#define	CLUT_TEXT			(CLUT_TIME * TIME_COUNT)

// HuC6270 の VRAM（ワード）
#define	VRAM_BAT			(0x0000)		// 64 × 32
#define	VRAM_SAT			(0x0800)
#define	VRAM_TOWN			(0x1000)
#define	VRAM_LOCO			(0x4000)
#define	VRAM_TILE(address)	((address) >> 4)

// KRAM（ワード）
#define	KRAM_TEXT_BAT		(0x0000)		// 32 × 32
#define	KRAM_TEXT			(0x0800)
#define	KRAM_UNIT(address)	((address) >> 10)	// BAT と CG のレジスタは、1024 ワード単位

// スプライト
#define	SPRITE_MAX			(64)
#define	SPRITE_WORDS		(4)
#define	SPRITE_X			(32)			// 画面の左上の座標
#define	SPRITE_Y			(64)
#define	SPRITE_32X16		(0x0100)
#define	SPRITE_FRONT		(0x0080)		// BG より手前
#define	PATTERN_WORDS		(64)			// 16x16 の絵のワード数

// loco.ssg の中の、絵の場所（16x16 の番号）。上の段が機関車、下の段が煙
#define	LOCO_PATTERN(no)	((no) * 16)
#define	SMOKE_PATTERN(no)	(((no) >> 1) * 16 + 2 + ((no) & 1))

#define	LOCO_X				(96)
#define	LOCO_Y				(138)
#define	LOCO_FRAMES			(4)
#define	LOCO_TIME			(2)				// 車輪の1コマのフレーム数、2の何乗か
#define	LOCO_SPEED			(1)				// 1フレームに進むドット数
#define	SMOKE_COUNT			(4)
#define	SMOKE_TIME			(4)				// 煙が、次の大きさになるまでのフレーム数、2の何乗か
#define	SMOKE_LIFE			(SMOKE_COUNT << SMOKE_TIME)

static unsigned short sSat[SPRITE_MAX][SPRITE_WORDS];
static int sSpriteCount;
static volatile int sVblank;								// 帰線期間が来た回数

// KING の BG0 が、8ドットを出す間に KRAM を読む順番。4色なので、絵は1ワードで済む
static const unsigned short sMicro[] = {
	KING_BG_READ_BAT(0), KING_BG_READ_NONE, KING_BG_READ_BLOCK(0, 0), KING_BG_READ_NONE,
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
};

static void OnVblank(void);
static void InitSup(void);
static void InitKing(void);
static void InitNt(void);
static void SetTime(int time);
static void AddSprite(int x, int y, int pattern, int attribute);
static void DrawLoco(int frame);
static void WaitVblank(void);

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
// Desc		: HuC6270 を決めて、町と機関車を送る。#0 だけを使う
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
		sup_write_reg(chip, SUP_MEMORY_WIDTH, SUP_BG_64X32);		// town.tmap と同じ大きさ
		sup_write_reg(chip, SUP_H_SYNC, 0x0202);
		sup_write_reg(chip, SUP_H_DISPLAY, 0x041F);
		sup_write_reg(chip, SUP_V_SYNC, 0x1102);
		sup_write_reg(chip, SUP_V_DISPLAY, 0x00EF);
		sup_write_reg(chip, SUP_V_END, 0x0002);
		sup_write_reg(chip, SUP_DMA_CONTROL, 0);
		sup_read_status(chip);
	}
	filePictureToSup(gTownScg, 0, VRAM_TOWN);
	filePictureToSup(gLocoSsg, 0, VRAM_LOCO);
	fileMapToSup(gTownMap, 0, VRAM_BAT, VRAM_TILE(VRAM_TOWN));
	sup_fill_vram(0, VRAM_SAT, 0, SPRITE_MAX * SPRITE_WORDS);

	// スプライトの表は、毎フレーム、自動で読ませる
	sup_write_reg(0, SUP_DMA_CONTROL, SUP_DMA_SPRITE_REPEAT);
	sup_write_reg(0, SUP_SPRITE_TABLE, VRAM_SAT);
}
//--------------------------------------------------------------------------------------------------
// InitKing
// Desc		: KING の BG0 を決めて、字を送る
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

	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_BLOCK_4COLOR));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ORDER(0, 1));
	king_write_reg(KING_BG_WRAP, 0x0001);
	king_write_reg(KING_BG_BAT0, KRAM_UNIT(KRAM_TEXT_BAT));
	king_write_reg(KING_BG_SUB_BAT0, KRAM_UNIT(KRAM_TEXT_BAT));
	king_write_reg(KING_BG_CG0, KRAM_UNIT(KRAM_TEXT));
	king_write_reg(KING_BG_SUB_CG0, KRAM_UNIT(KRAM_TEXT));
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(8, 8) | KING_BG_SUB_SIZE(8, 8));
	king_write_reg(KING_BG_SCROLL_X0, 0);
	king_write_reg(KING_BG_SCROLL_Y0, 0);

	filePictureToKing(gTextKcg, KRAM_TEXT);
	fileMapToKing(gTextMap, KRAM_TEXT_BAT, 0);		// 絵の先頭は、KING_BG_CG0 で決めたので、足す番号は 0
}
//--------------------------------------------------------------------------------------------------
// InitNt
// Desc		: HuC6261 を決める。パレットと、面の重なり。表示はまだしない
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitNt(void)
{
	SetTime(0);
	fileClut(gTownClut, CLUT_TEXT);
	nt_write_reg(NT_PALETTE_BASE0, NT_PALETTE_BASE(PALETTE_TOWN, PALETTE_SPRITE));
	nt_write_reg(NT_PALETTE_BASE1, NT_PALETTE_BASE(PALETTE_TEXT, PALETTE_TEXT));
	nt_write_reg(NT_PRIORITY0, NT_PRIORITY_SUP(4, 5, 0));
	nt_write_reg(NT_PRIORITY1, NT_PRIORITY_KING(6, 1, 2, 3));
	nt_write_reg(NT_BLEND, 0);
}
//--------------------------------------------------------------------------------------------------
// SetTime
// Desc		: 時刻の色にする。絵とマップは、そのまま
// Param	: 0=昼、1=夕、2=夜
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SetTime(int time)
{
	int i;

	for (i = 0; i < CLUT_TIME; i++) {
		fileClut(gTownClut, time * CLUT_TIME + i);
	}
}
//--------------------------------------------------------------------------------------------------
// AddSprite
// Desc		: スプライトを、表に足す
// Param	: X
//			: Y
//			: loco.ssg の中の番号
//			: SPRITE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddSprite(int x, int y, int pattern, int attribute)
{
	unsigned short *sprite;

	sprite = sSat[sSpriteCount];
	sprite[0] = y + SPRITE_Y;
	sprite[1] = x + SPRITE_X;
	sprite[2] = (VRAM_LOCO + pattern * PATTERN_WORDS) >> 5;
	sprite[3] = attribute | SPRITE_FRONT;
	sSpriteCount++;
}
//--------------------------------------------------------------------------------------------------
// DrawLoco
// Desc		: 機関車と煙を、表に足す。煙は、だんだん大きくなりながら、後ろへ流れる
// Param	: 走ったフレーム数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawLoco(int frame)
{
	int age;
	int i;

	for (i = 0; i < SMOKE_COUNT; i++) {
		age = (frame + (i << SMOKE_TIME)) % SMOKE_LIFE;
		if (frame >= age) {
			AddSprite(LOCO_X + 14 - age, LOCO_Y - 14 - (age >> 2), SMOKE_PATTERN(age >> SMOKE_TIME), 0);
		}
	}
	AddSprite(LOCO_X, LOCO_Y, LOCO_PATTERN((frame >> LOCO_TIME) % LOCO_FRAMES), SPRITE_32X16);
}
//--------------------------------------------------------------------------------------------------
// WaitVblank
// Desc		: 次の垂直帰線期間まで待つ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void WaitVblank(void)
{
	int vblank;

	vblank = sVblank;
	while (vblank == sVblank) {
		;
	}
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: 入り口。I で時刻を変える。RUN で止まる、走る。SELECT で終わる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void main(void)
{
	int frame;
	int time;
	int isRunning;
	int i;

	sVblank = 0;
	frame = 0;
	time = 0;
	isRunning = 1;

	nt_write_reg(NT_CONTROL, 0);			// 準備ができるまで、何も出さない
	InitSup();
	InitKing();
	InitNt();
	padInit();

	irq_set_handler(IRQ_LEVEL_SUP0, OnVblank);
	irq_set_level(IRQ_LEVEL_MIN);
	irq_write_reg(IRQ_MASK, IRQ_ALL & ~IRQ_SUP0);
	irq_enable();
	sup_write_reg(0, SUP_CONTROL, SUP_STEP_1 | SUP_SHOW_BG | SUP_SHOW_SPRITE | SUP_IRQ_VBLANK);
	WaitVblank();
	nt_write_reg(NT_CONTROL, NT_LINE_263 | NT_DOT_5MHZ | NT_SHOW_BG | NT_SHOW_SPRITE | NT_SHOW_KING0);

	while ((padTrigger() & KPORT_PAD_SELECT) == 0) {
		sSpriteCount = 0;
		DrawLoco(frame);
		for (i = sSpriteCount; i < SPRITE_MAX; i++) {
			sSat[i][0] = 0;					// 使わなかったところは、画面の外（Y が 0）に置く
		}

		// ここから、画面に触る。帰線期間の中で済ませる
		WaitVblank();
		sup_write_reg(0, SUP_SCROLL_X, frame * LOCO_SPEED);
		sup_write_vram(0, VRAM_SAT, sSat[0], SPRITE_MAX * SPRITE_WORDS);
		padUpdate();
		if ((padTrigger() & KPORT_PAD_1) != 0) {
			time = (time + 1) % TIME_COUNT;
			SetTime(time);
		}
		if ((padTrigger() & KPORT_PAD_RUN) != 0) {
			isRunning = !isRunning;
		}
		frame += isRunning;
	}

	irq_disable();
	irq_write_reg(IRQ_MASK, IRQ_ALL);
	nt_write_reg(NT_CONTROL, 0);
	sup_write_reg(0, SUP_CONTROL, 0);
	king_write_reg(KING_BG_MODE, 0);
	king_write_reg(KING_BG_PRIORITY, 0);
}
