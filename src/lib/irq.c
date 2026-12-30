//--------------------------------------------------------------------------------------------------
// File		: irq.c
// Desc		: 割り込み（CPU と、割り込みコントローラ）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include "io.h"

#define	PSW_ID				(0x1000)	// 1 で割り込みを禁止
#define	PSW_LEVEL_SHIFT		(16)		// 受け付けるレベル
#define	PSW_LEVEL_MASK		(0xF0000)

// ハンドラの表。レベル15 が先頭で、中身はアドレスではなく、ハンドラへ飛ぶ jr 命令
#define	VECTOR_TABLE		(0x7FC0)
#define	VECTOR_LEVEL_MAX	(15)
#define	OPCODE_JR			(0xA800)
#define	JR_HIGH_MASK		(0x03FF)	// 飛び先までの距離の、上位10ビット

// 命令キャッシュを、1エントリ（8バイト）だけ消す。有効にするビットとは、同時に書けない
#define	CHCW_CLEAR_ONE		(0x101)
#define	CHCW_ENTRY(address)	((((address) >> 3) & 0x7F) << 20)

//--------------------------------------------------------------------------------------------------
// irq_enable
// Desc		: CPU の割り込みを許可する
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void irq_enable(void)
{
	_PSW &= ~PSW_ID;
}
//--------------------------------------------------------------------------------------------------
// irq_disable
// Desc		: CPU の割り込みを禁止する
// Param	: なし
// Return	: 禁止する前の PSW。irq_restore に渡す
//--------------------------------------------------------------------------------------------------
unsigned long irq_disable(void)
{
	unsigned long psw;

	psw = _PSW;
	_PSW = psw | PSW_ID;
	return (psw);
}
//--------------------------------------------------------------------------------------------------
// irq_restore
// Desc		: CPU の割り込みを、irq_disable の前の状態に戻す
// Param	: irq_disable の戻り値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void irq_restore(unsigned long psw)
{
	_PSW = (_PSW & ~PSW_ID) | (psw & PSW_ID);
}
//--------------------------------------------------------------------------------------------------
// irq_set_level
// Desc		: CPU が受け付ける、一番低いレベルを決める
// Param	: レベル（IRQ_LEVEL_*）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void irq_set_level(int level)
{
	_PSW = (_PSW & ~PSW_LEVEL_MASK) | (level << PSW_LEVEL_SHIFT);
}
//--------------------------------------------------------------------------------------------------
// irq_set_handler
// Desc		: 割り込みのハンドラを登録する。表に、ハンドラへ飛ぶ命令を書く。書いている途中に割り込まれないように、禁止しておく
// Param	: レベル（IRQ_LEVEL_*）
//			: ハンドラ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void irq_set_handler(int level, void (*handler)())
{
	volatile unsigned short *vector;
	unsigned long psw;
	unsigned long chcw;
	long offset;

	vector = (volatile unsigned short *)(VECTOR_TABLE + (VECTOR_LEVEL_MAX - level) * 4);
	offset = (long)handler - (long)vector;

	psw = irq_disable();
	vector[0] = OPCODE_JR | ((offset >> 16) & JR_HIGH_MASK);
	vector[1] = offset;
	chcw = _CHCW;
	_CHCW = CHCW_CLEAR_ONE | CHCW_ENTRY((long)vector);
	_CHCW = chcw;
	irq_restore(psw);
}
//--------------------------------------------------------------------------------------------------
// irq_write_reg
// Desc		: 割り込みコントローラのレジスタに書く
// Param	: 番号（IRQ_*）
//			: 値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void irq_write_reg(int reg, unsigned short data)
{
	OUT16(reg, data);
}
//--------------------------------------------------------------------------------------------------
// irq_read_reg
// Desc		: 割り込みコントローラのレジスタを読む
// Param	: 番号（IRQ_*）
// Return	: 値
//--------------------------------------------------------------------------------------------------
unsigned short irq_read_reg(int reg)
{
	return (IN16(reg));
}
