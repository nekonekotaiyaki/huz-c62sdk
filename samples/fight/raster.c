//--------------------------------------------------------------------------------------------------
// File		: raster.c
// Desc		: 線ごとの書き換え
//			: KING のラスター割り込みは、1度に1つの線しか待てない。書いたら、次に待つ線を決める、をくり返す
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include <huz/king.h>
#include <huz/nt.h>
#include "raster.h"

#define	LINE_COUNT			(240)
#define	TOP_RASTER			(22)		// 線 0 が出るラスター
#define	SET_MAX				(10)			// 1本の線で書くレジスタの、平均の上限
#define	TABLE_SIZE			(LINE_COUNT * (2 + SET_MAX * 2) + 1)

// 表の形: 割り込むラスター、レジスタの数、（番号、値）……。ラスターが END なら、終わり
#define	END					(0xFFFF)
#define	REG_NT				(0x100)		// 番号に付けておく、HuC6261 の印

static unsigned short sTables[2][TABLE_SIZE];
static unsigned short *sBuild;			// 作っているところ
static unsigned short *sBuildCount;		// 今の線の、レジスタの数
static int sBuildNo;					// 作っている方の表
static int sLines;
static volatile int sIsReady;			// 作り終わっていて、次の画面から使う
static const unsigned short *volatile sTop;		// 使っている表。0 なら、何もしない
static const unsigned short *sNow;		// 次の割り込みで書くところ
static int sCount;

static void Wait(int raster);
static void OnRaster(void);

//--------------------------------------------------------------------------------------------------
// Wait
// Desc		: 次に割り込むラスターを決める
// Param	: ラスター。END なら、この画面では、もう割り込まない
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Wait(int raster)
{
	if (raster != END) {
		king_write_reg(KING_KR_RASTER, raster);
		king_write_reg(KING_KR_CONTROL, KING_KR_IRQ_RASTER);
	}
}
//--------------------------------------------------------------------------------------------------
// OnRaster
// Desc		: ラスター割り込み。表の1本分を書く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void interrupt OnRaster(void)
{
	const unsigned short *p;
	int count;
	int reg;

	IRQ_SAVE;

	// 割り込まれた側も、KING のレジスタの番号を選んでいる途中かもしれないので、あとで戻す
	reg = KING_STATUS_REG(king_read_status());
	king_write_reg(KING_KR_CONTROL, 0);
	king_read_status();							// 割り込みの印を消す

	p = sNow;
	for (count = *p++; count > 0; count--) {
		if ((p[0] & REG_NT) != 0) {
			nt_write_reg(p[0] & ~REG_NT, p[1]);
		}
		else {
			king_write_reg(p[0], p[1]);
		}
		p += 2;
	}
	sNow = p + 1;
	Wait(p[0]);
	king_select_reg(reg);
}
//--------------------------------------------------------------------------------------------------
// rasterInit
// Desc		: 使えるようにする。表ができるまでは、何もしない
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void rasterInit(void)
{
	sTop = 0;
	sIsReady = 0;
	sBuildNo = 0;
	sCount = 0;
	king_write_reg(KING_KR_CONTROL, 0);
	irq_set_handler(IRQ_LEVEL_KING, OnRaster);
	irq_write_reg(IRQ_MASK, irq_read_reg(IRQ_MASK) & ~IRQ_KING);
}
//--------------------------------------------------------------------------------------------------
// rasterExit
// Desc		: 止める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void rasterExit(void)
{
	unsigned int psw;

	psw = irq_disable();
	sTop = 0;
	sIsReady = 0;
	king_write_reg(KING_KR_CONTROL, 0);
	irq_write_reg(IRQ_MASK, irq_read_reg(IRQ_MASK) | IRQ_KING);
	irq_restore(psw);
}
//--------------------------------------------------------------------------------------------------
// rasterFrame
// Desc		: 垂直帰線期間の割り込みから呼ぶ。新しい表があれば替えて、最初の線を待つ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void rasterFrame(void)
{
	int reg;

	if (sIsReady) {
		sTop = sTables[sBuildNo ^ 1];
		sIsReady = 0;
	}
	if (sTop == 0) {
		return;
	}
	reg = KING_STATUS_REG(king_read_status());
	sNow = sTop + 1;
	Wait(sTop[0]);
	king_select_reg(reg);
}
//--------------------------------------------------------------------------------------------------
// rasterBegin
// Desc		: 表を作り始める。前の表がまだ使われていなければ、先にやめさせる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void rasterBegin(void)
{
	sIsReady = 0;
	sBuild = sTables[sBuildNo];
	sLines = 0;
}
//--------------------------------------------------------------------------------------------------
// rasterLine
// Desc		: 線を足す。書いた値は次のラスターから効くので、1つ前のラスターで割り込む
// Param	: 線（0〜239）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void rasterLine(int line)
{
	*sBuild++ = line + TOP_RASTER - 1;
	sBuildCount = sBuild++;
	*sBuildCount = 0;
	sLines++;
}
//--------------------------------------------------------------------------------------------------
// rasterSet
// Desc		: 今の線に、KING のレジスタを足す
// Param	: 番号（KING_*。16ビットのもの）
//			: 値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void rasterSet(int reg, int value)
{
	*sBuild++ = reg;
	*sBuild++ = value;
	(*sBuildCount)++;
}
//--------------------------------------------------------------------------------------------------
// rasterSetNt
// Desc		: 今の線に、HuC6261 のレジスタを足す
// Param	: 番号（NT_*）
//			: 値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void rasterSetNt(int reg, int value)
{
	rasterSet(reg | REG_NT, value);
}
//--------------------------------------------------------------------------------------------------
// rasterEnd
// Desc		: 表を閉じる。次の画面から使われる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void rasterEnd(void)
{
	*sBuild = END;
	sCount = sLines;
	sBuildNo ^= 1;
	sIsReady = 1;
}
//--------------------------------------------------------------------------------------------------
// rasterCount
// Desc		: 今の表で、1画面に割り込む回数
// Param	: なし
// Return	: 回数
//--------------------------------------------------------------------------------------------------
int rasterCount(void)
{
	return (sCount);
}
