//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: huz-ace で作ったファイルを、そのまま表示する
//			: 奥から、HuC6270 の BG（町）、スプライト（機関車と人）、KING の BG0（字。4色）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "anime.h"
#include "file.h"
#include "pad.h"
#include "sprite.h"

// パレットの分け方。huz-ace の「シーン」の送り先と合わせる
#define	PALETTE_TOWN		(0)
#define	PALETTE_TEXT		(128)
#define	PALETTE_SPRITE		(256)

// シーンの中の並び。時刻ごとに、町とスプライトの2本。最後に、字
#define	CLUT_TIME			(2)
#define	TIME_COUNT			(3)				// 昼、夕、夜
#define	CLUT_TEXT			(CLUT_TIME * TIME_COUNT)

// HuC6270 の VRAM（ワード）
#define	VRAM_BAT			(0x0000)		// 64 × 32
#define	VRAM_SAT			(0x0800)
#define	VRAM_TOWN			(0x1000)
#define	VRAM_LOCO			(0x4000)
#define	VRAM_KID			(0x5000)
#define	VRAM_TILE(address)	((address) >> 4)

// KRAM（ワード）
#define	KRAM_TEXT_BAT		(0x0000)		// 32 × 32
#define	KRAM_TEXT			(0x0800)
#define	KRAM_UNIT(address)	((address) >> 10)	// BAT と CG のレジスタは、1024 ワード単位

#define	SAT_WORDS			(256)			// 64枚 × 4
#define	WORLD_WIDTH			(512)			// 町の幅。端まで行くと、つながっている
#define	SCREEN_WIDTH		(256)

// 機関車。煙だけは、フォームではなく、1枚ずつ置く（だんだん流れていくので）
#define	LOCO_RUN			(0)				// loco.anm の動きの番号
#define	LOCO_STOP			(1)
#define	LOCO_Y				(154)
#define	LOCO_SPEED			(1)				// 1フレームに進むドット数
#define	SMOKE_PATTERN(no)	((((no) >> 1) * 16 + 2 + ((no) & 1)) * 2)	// loco.ssg の、2段目の左から4つ
#define	SMOKE_PALETTE		(5)
#define	SMOKE_COUNT			(4)
#define	SMOKE_TIME			(4)				// 煙が、次の大きさになるまでのフレーム数、2の何乗か
#define	SMOKE_LIFE			(SMOKE_COUNT << SMOKE_TIME)

// 人
#define	KID_STAND			(0)				// kid.anm の動きの番号
#define	KID_WALK			(1)
#define	KID_Y				(110)
#define	KID_SPEED			(1)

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
static int ToScreen(int x, int camera);
static void DrawLoco(const ANIME *anime, int x, int frame);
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
// Desc		: HuC6270 を決めて、町とスプライトの絵を送る。#0 だけを使う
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
	filePictureToSup(gKidSsg, 0, VRAM_KID);
	fileMapToSup(gTownMap, 0, VRAM_BAT, VRAM_TILE(VRAM_TOWN));
	sup_fill_vram(0, VRAM_SAT, 0, SAT_WORDS);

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
// ToScreen
// Desc		: 町の中の場所を、画面の場所にする。町はつながっているので、近いほうの回り方で数える
// Param	: 町の中の X
//			: 画面の左端の、町の中の X
// Return	: 画面の X（-128〜383）
//--------------------------------------------------------------------------------------------------
static int ToScreen(int x, int camera)
{
	return (((x - camera + WORLD_WIDTH / 4) & (WORLD_WIDTH - 1)) - WORLD_WIDTH / 4);
}
//--------------------------------------------------------------------------------------------------
// DrawLoco
// Desc		: 機関車と煙を置く。煙は、だんだん大きくなりながら、後ろへ流れる
// Param	: 機関車の動き
//			: 画面の X
//			: 走ったフレーム数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawLoco(const ANIME *anime, int x, int frame)
{
	int age;
	int i;

	for (i = 0; i < SMOKE_COUNT; i++) {
		age = (frame + (i << SMOKE_TIME)) % SMOKE_LIFE;
		if (frame >= age) {
			spriteAdd(x - 2 - age, LOCO_Y - 30 - (age >> 2), SPRITE_PATTERN(VRAM_LOCO) + SMOKE_PATTERN(age >> SMOKE_TIME), SMOKE_PALETTE);
		}
	}
	spriteForm(gLocoFrm, animeForm(anime), x + animeX(anime), LOCO_Y + animeY(anime), SPRITE_PATTERN(VRAM_LOCO), 0);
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
// Desc		: 入り口。左右で歩く。I で時刻を変える。RUN で、機関車が止まる、走る。SELECT で終わる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void main(void)
{
	ANIME loco;
	ANIME kid;
	int locoFrame;
	int kidX;
	int camera;
	int time;
	int isRunning;
	int isLeft;

	sVblank = 0;
	locoFrame = 0;
	kidX = SCREEN_WIDTH / 2;
	time = 0;
	isRunning = 1;
	isLeft = 0;
	animeStart(&loco, gLocoAnm, LOCO_RUN);
	animeStart(&kid, gKidAnm, KID_STAND);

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
		// 人。歩いている間だけ、歩く動きにする。左向きの絵はないので、フォームごと裏返す
		if ((padNow() & (KPORT_PAD_LEFT | KPORT_PAD_RIGHT)) != 0) {
			isLeft = ((padNow() & KPORT_PAD_LEFT) != 0);
			kidX = (kidX + (isLeft ? -KID_SPEED : KID_SPEED)) & (WORLD_WIDTH - 1);
			animeChange(&kid, KID_WALK);
		}
		else {
			animeChange(&kid, KID_STAND);
		}
		animeUpdate(&kid);

		// 機関車
		if ((padTrigger() & KPORT_PAD_RUN) != 0) {
			isRunning = !isRunning;
			animeChange(&loco, isRunning ? LOCO_RUN : LOCO_STOP);
		}
		locoFrame += isRunning;
		animeUpdate(&loco);

		// 人が、いつも画面の真ん中に来るように、町のほうを動かす
		camera = kidX - SCREEN_WIDTH / 2;
		spriteBegin();
		spriteForm(gKidFrm, animeForm(&kid), SCREEN_WIDTH / 2 + animeX(&kid), KID_Y + animeY(&kid), SPRITE_PATTERN(VRAM_KID), isLeft);
		DrawLoco(&loco, ToScreen(locoFrame * LOCO_SPEED, camera), locoFrame);

		// ここから、画面に触る。帰線期間の中で済ませる
		WaitVblank();
		sup_write_reg(0, SUP_SCROLL_X, camera & (WORLD_WIDTH - 1));
		spriteSend(0, VRAM_SAT);
		padUpdate();
		if ((padTrigger() & KPORT_PAD_1) != 0) {
			time = (time + 1) % TIME_COUNT;
			SetTime(time);
		}
	}

	irq_disable();
	irq_write_reg(IRQ_MASK, IRQ_ALL);
	nt_write_reg(NT_CONTROL, 0);
	sup_write_reg(0, SUP_CONTROL, 0);
	king_write_reg(KING_BG_MODE, 0);
	king_write_reg(KING_BG_PRIORITY, 0);
}
