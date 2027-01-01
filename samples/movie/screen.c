//--------------------------------------------------------------------------------------------------
// File		: screen.c
// Desc		: 画面
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "screen.h"
#include "text.h"

#define	SHOW				(NT_LINE_263 | NT_DOT_5MHZ | NT_SHOW_BG)

static volatile int sVblank;			// 帰線期間が来た回数
static int sLast;						// 前に screenWait を抜けたときの回数

static void OnVblank(void);
static void InitSup(void);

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
}
//--------------------------------------------------------------------------------------------------
// screenInit
// Desc		: 画面を使えるようにする。字だけが出る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenInit(void)
{
	nt_write_reg(NT_CONTROL, 0);
	InitSup();
	textInit();

	// KING の BG は使わない
	king_write_reg(KING_KRAM_MODE, 1);
	king_write_reg(KING_BG_MODE, 0);
	king_write_reg(KING_BG_PRIORITY, 0);

	nt_write_reg(NT_PALETTE_BASE0, NT_PALETTE_BASE(SCREEN_PALETTE_TEXT, SCREEN_PALETTE_TEXT));
	nt_write_reg(NT_PRIORITY0, NT_PRIORITY_SUP(6, 7, 1));		// 動画は、字より奥
	nt_write_reg(NT_PRIORITY1, NT_PRIORITY_KING(2, 3, 4, 5));
	nt_write_reg(NT_BLEND, 0);

	sVblank = 0;
	sLast = 0;
	irq_set_handler(IRQ_LEVEL_SUP0, OnVblank);
	irq_set_level(IRQ_LEVEL_MIN);
	irq_write_reg(IRQ_MASK, IRQ_ALL & ~IRQ_SUP0);
	irq_enable();
	sup_write_reg(0, SUP_CONTROL, SUP_STEP_1 | SUP_SHOW_BG | SUP_IRQ_VBLANK);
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
}
//--------------------------------------------------------------------------------------------------
// screenShowMovie
// Desc		: 動画の面を、出すか消すか
// Param	: 0 以外なら、出す
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenShowMovie(int isShow)
{
	nt_write_reg(NT_CONTROL, isShow ? (SHOW | NT_SHOW_RAINBOW) : SHOW);
}
//--------------------------------------------------------------------------------------------------
// screenWait
// Desc		: 次の垂直帰線期間まで待つ。処理が長引いて、もう過ぎていたら、すぐ戻る。回数が合うので、動画が音から遅れない
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenWait(void)
{
	while (sVblank == sLast) {
		;
	}
	sLast++;
}
//--------------------------------------------------------------------------------------------------
// screenSync
// Desc		: 過ぎてしまった帰線期間を忘れる。長い読み込みのあとに呼ぶ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenSync(void)
{
	sLast = sVblank;
}
