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
#include "raster.h"
#include "text.h"

#define	SHOW				(NT_LINE_263 | NT_DOT_5MHZ | NT_SHOW_BG)		// スプライトも、BG の扱いで出る
#define	SUP_SHOW			(SUP_STEP_1 | SUP_SHOW_SPRITE | SUP_IRQ_VBLANK)
#define	SAT_WORDS			(256)

static volatile int sVblank;			// 帰線期間が来た回数
static int sLast;						// 前に screenWait を抜けたときの回数
static int sSpin;						// 待っている間に、数えた回数
static int sSpinMax;					// 何もしないで、1画面ずっと待ったときの回数
static int sPlanes;						// 出している面
static int sIsText;

static void OnVblank(void);
static void InitSup(void);
static void Show(void);

//--------------------------------------------------------------------------------------------------
// OnVblank
// Desc		: 垂直帰線期間の割り込み。次の画面の、線ごとの書き換えも、ここで始める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void interrupt OnVblank(void)
{
	IRQ_SAVE;

	if ((sup_read_status(0) & SUP_STATUS_VBLANK) != 0) {
		sVblank++;
		rasterFrame();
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
	screenClearSprites();
	sup_write_reg(0, SUP_DMA_CONTROL, SUP_DMA_SPRITE_REPEAT);		// スプライトの表は、毎フレーム、自動で読ませる
	sup_write_reg(0, SUP_SPRITE_TABLE, SCREEN_VRAM_SAT);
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

	// KING の BG は、ページが決める
	king_write_reg(KING_KRAM_MODE, 1);
	king_write_reg(KING_KRAM_PAGE, 0);
	king_write_reg(KING_KR_CONTROL, 0);
	king_write_reg(KING_KS_CONTROL, 0);
	king_write_reg(KING_BG_MODE, 0);
	king_write_reg(KING_BG_PRIORITY, 0);

	nt_write_reg(NT_PALETTE_BASE0, NT_PALETTE_BASE(SCREEN_PALETTE_TEXT, SCREEN_PALETTE_TEXT));
	nt_write_reg(NT_PALETTE_BASE1, NT_PALETTE_BASE(SCREEN_PALETTE_KING, SCREEN_PALETTE_KING1));
	nt_write_reg(NT_PRIORITY0, NT_PRIORITY_SUP(6, 7, 1));
	nt_write_reg(NT_PRIORITY1, NT_PRIORITY_KING(2, 3, 4, 5));
	nt_write_reg(NT_BLEND, 0);

	sVblank = 0;
	sLast = 0;
	irq_set_handler(IRQ_LEVEL_SUP0, OnVblank);
	irq_set_level(IRQ_LEVEL_MIN);
	irq_write_reg(IRQ_MASK, irq_read_reg(IRQ_MASK) & ~IRQ_SUP0);
	sup_write_reg(0, SUP_CONTROL, SUP_SHOW);
	// 何もしない1画面で、どれだけ数えられるかを、先に測っておく
	screenWait();
	screenWait();
	sSpinMax = sSpin;
	sIsText = 1;
	screenSetPlanes(0);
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
	sup_write_reg(0, SUP_CONTROL, 0);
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
// Show
// Desc		: 面の出し入れを書く。字だけを消すときは、HuC6270 の中で BG を止める。HuC6261 で消すと、スプライトも消える
//			: 線ごとの書き換えも HuC6261 に書くので、間に入られないようにする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Show(void)
{
	unsigned int psw;

	psw = irq_disable();
	nt_write_reg(NT_CONTROL, SHOW | sPlanes);
	sup_write_reg(0, SUP_CONTROL, SUP_SHOW | (sIsText ? SUP_SHOW_BG : 0));
	irq_restore(psw);
}
//--------------------------------------------------------------------------------------------------
// screenSetPlanes
// Desc		: 出す面を決める
// Param	: NT_SHOW_KING0 などを足したもの。0 なら、字だけ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenSetPlanes(int planes)
{
	sPlanes = planes;
	Show();
}
//--------------------------------------------------------------------------------------------------
// screenShowText
// Desc		: 字を、出すか消すか
// Param	: 0 以外なら、出す
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenShowText(int isShow)
{
	sIsText = isShow;
	Show();
}
//--------------------------------------------------------------------------------------------------
// screenReset
// Desc		: 前のページが変えたものを、元に戻す。線ごとの書き換えを止めてから呼ぶこと
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenReset(void)
{
	screenSetPlanes(0);
	screenClearSprites();
	sup_write_reg(1, SUP_CONTROL, 0);
	nt_write_reg(NT_PALETTE_BASE1, NT_PALETTE_BASE(SCREEN_PALETTE_KING, SCREEN_PALETTE_KING1));
	nt_write_reg(NT_PRIORITY0, SCREEN_PRIORITY);
	nt_write_reg(NT_BLEND, 0);
}
//--------------------------------------------------------------------------------------------------
// screenIsText
// Desc		: 字を出しているか
// Param	: なし
// Return	: 出していれば 0 以外
//--------------------------------------------------------------------------------------------------
int screenIsText(void)
{
	return (sIsText);
}
//--------------------------------------------------------------------------------------------------
// screenClearSprites
// Desc		: スプライトを全部消す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void screenClearSprites(void)
{
	sup_fill_vram(0, SCREEN_VRAM_SAT, 0, SAT_WORDS);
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
