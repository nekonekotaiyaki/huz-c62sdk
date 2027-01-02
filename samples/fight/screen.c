//--------------------------------------------------------------------------------------------------
// File		: screen.c
// Desc		: 画面
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "raster.h"
#include "screen.h"
#include "text.h"

#define	SHOW				(NT_LINE_263 | NT_DOT_5MHZ | NT_SHOW_BG | NT_SHOW_SPRITE | NT_SHOW_KING0 | NT_SHOW_KING1)
#define	SAT_WORDS			(256)
#define	SHADOW_RATE			(4)			// 影の濃さ（/8）

static volatile int sVblank;			// 帰線期間が来た回数
static int sLast;						// 前に screenWait を抜けたときの回数
static int sSpin;						// 待っている間に、数えた回数
static int sSpinMax;					// 何もしないで、1画面ずっと待ったときの回数

static void OnVblank(void);
static void InitSup(void);

//--------------------------------------------------------------------------------------------------
// OnVblank
// Desc		: 垂直帰線期間の割り込み。次の画面の、線ごとの書き換えも、ここで始める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void interrupt OnVblank(void)
{
	IRQ_SAVE;

	if ((sup_read_status(SCREEN_FRONT) & SUP_STATUS_VBLANK) != 0) {
		sVblank++;
		rasterFrame();
	}
}
//--------------------------------------------------------------------------------------------------
// InitSup
// Desc		: HuC6270 を、2個とも同じ形にする。割り込みは、0番だけ
//			: 画面の形の値は、HuC6261 のマニュアルの 2.9（256ドット、5MHz）
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitSup(void)
{
	int chip;

	for (chip = 0; chip < SCREEN_CHIPS; chip++) {
		sup_write_reg(chip, SUP_CONTROL, 0);
		sup_write_reg(chip, SUP_SCROLL_X, 0);
		sup_write_reg(chip, SUP_SCROLL_Y, 0);
		sup_write_reg(chip, SUP_MEMORY_WIDTH, SUP_BG_32X32);
		sup_write_reg(chip, SUP_H_SYNC, 0x0202);
		sup_write_reg(chip, SUP_H_DISPLAY, 0x041F);
		sup_write_reg(chip, SUP_V_SYNC, 0x1102);
		sup_write_reg(chip, SUP_V_DISPLAY, 0x00EF);
		sup_write_reg(chip, SUP_V_END, 0x0002);
		sup_fill_vram(chip, SCREEN_VRAM_SAT, 0, SAT_WORDS);
		sup_write_reg(chip, SUP_DMA_CONTROL, SUP_DMA_SPRITE_REPEAT);		// スプライトの表は、毎フレーム、自動で読ませる
		sup_write_reg(chip, SUP_SPRITE_TABLE, SCREEN_VRAM_SAT);
		sup_read_status(chip);
	}
}
//--------------------------------------------------------------------------------------------------
// screenInit
// Desc		: 画面を使えるようにする。KING の面は、stageInit が決める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenInit(void)
{
	nt_write_reg(NT_CONTROL, 0);
	InitSup();
	textInit();

	king_write_reg(KING_KRAM_MODE, 1);
	king_write_reg(KING_KRAM_PAGE, 0);
	king_write_reg(KING_KR_CONTROL, 0);
	king_write_reg(KING_KS_CONTROL, 0);
	king_write_reg(KING_BG_MODE, 0);
	king_write_reg(KING_BG_PRIORITY, 0);

	// 2個の HuC6270 のスプライトは、HuC6261 から見ると、どちらも同じ「スプライト」。パレットも優先順位も、1組しかない
	nt_write_reg(NT_PALETTE_BASE0, NT_PALETTE_BASE(SCREEN_PALETTE_TEXT, SCREEN_PALETTE_SPRITE));
	nt_write_reg(NT_PALETTE_BASE1, NT_PALETTE_BASE(SCREEN_PALETTE_KING, SCREEN_PALETTE_KING));
	nt_write_reg(NT_PRIORITY0, NT_PRIORITY_SUP(7, 5, 0));
	nt_write_reg(NT_BLEND, NT_BLEND_SPR(1));
	nt_write_reg(NT_BLEND_SPRITE, 1 << SCREEN_SPRITE_SHADOW);
	nt_write_reg(NT_BLEND1_A, NT_BLEND_RATE(SHADOW_RATE, SHADOW_RATE, SHADOW_RATE));
	nt_write_reg(NT_BLEND1_B, NT_BLEND_RATE(8 - SHADOW_RATE, 8 - SHADOW_RATE, 8 - SHADOW_RATE));

	sVblank = 0;
	sLast = 0;
	irq_set_handler(IRQ_LEVEL_SUP0, OnVblank);
	irq_set_level(IRQ_LEVEL_MIN);
	irq_write_reg(IRQ_MASK, irq_read_reg(IRQ_MASK) & ~IRQ_SUP0);
	screenShowChip(SCREEN_FRONT, 1);
	screenShowChip(SCREEN_BACK, 1);

	// 何もしない1画面で、どれだけ数えられるかを、先に測っておく
	screenWait();
	screenWait();
	sSpinMax = sSpin;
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
	irq_write_reg(IRQ_MASK, irq_read_reg(IRQ_MASK) | IRQ_SUP0);
	nt_write_reg(NT_CONTROL, 0);
	sup_write_reg(SCREEN_FRONT, SUP_CONTROL, 0);
	sup_write_reg(SCREEN_BACK, SUP_CONTROL, 0);
}
//--------------------------------------------------------------------------------------------------
// screenWait
// Desc		: 次の垂直帰線期間まで待つ。処理が長引いて、もう過ぎていたら、すぐ戻る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenWait(void)
{
	sSpin = 0;
	while (sVblank == sLast) {
		sSpin++;
	}
	sLast++;
}
//--------------------------------------------------------------------------------------------------
// screenSync
// Desc		: 過ぎてしまった帰線期間を忘れる。長くかかる処理のあとに呼ぶ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenSync(void)
{
	sLast = sVblank;
}
//--------------------------------------------------------------------------------------------------
// screenIdle
// Desc		: 前の画面で、CPU が何もしないで待っていた時間
// Param	: なし
// Return	: 0〜100。大きいほど、ゲームに使える時間が残っている
//--------------------------------------------------------------------------------------------------
int screenIdle(void)
{
	return (sSpin * 100 / sSpinMax);
}
//--------------------------------------------------------------------------------------------------
// screenShowChip
// Desc		: HuC6270 の片方のスプライトを、出すか消すか。字（0番の BG）は、いつも出す
// Param	: SCREEN_FRONT か SCREEN_BACK
//			: 0 以外なら、出す
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenShowChip(int chip, int isShow)
{
	int control;

	control = SUP_STEP_1 | (isShow ? SUP_SHOW_SPRITE : 0);
	if (chip == SCREEN_FRONT) {
		control |= SUP_SHOW_BG | SUP_IRQ_VBLANK;
	}
	sup_write_reg(chip, SUP_CONTROL, control);
}
