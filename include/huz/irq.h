//--------------------------------------------------------------------------------------------------
// File		: irq.h
// Desc		: 割り込み（CPU と、割り込みコントローラ）
// 割り込みが来るまでに、門が3つある。全部開けると、ハンドラが呼ばれる
//   チップ                 : KING_KR_IRQ_RASTER など、チップごとの許可
//   割り込みコントローラ   : IRQ_MASK（どのチップを通すか）と、IRQ_PRIORITY*（チップごとのレベル）
//   CPU                    : irq_enable、irq_set_level
// 名前の後ろの < > は、マニュアルでの呼び名
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_IRQ_H__
#define	__HUZ_IRQ_H__

// CPU の割り込み。許可する、禁止する、禁止する前に戻す
// 短い間だけ禁止するとき: psw = irq_disable(); …… irq_restore(psw);
void irq_enable(void);
unsigned long irq_disable(void);
void irq_restore(unsigned long psw);

// CPU が受け付ける、一番低いレベル（IRQ_LEVEL_*）。これより低い割り込みは待たされる
void irq_set_level(int level);

// ハンドラを、割り込みのレベル（IRQ_LEVEL_*）に登録する
// ハンドラは、interrupt を付けて、最初に IRQ_SAVE を書く。IRQ_SAVE がないと、割り込まれた側のレジスタが壊れる
//   void interrupt handler(void)
//   {
//       IRQ_SAVE;
//       ……
//   }
void irq_set_handler(int level, void (*handler)());
#define	IRQ_SAVE	regsave at, ra0-ra3, rg0-rg9, ut

// 割り込みコントローラのレジスタ
void irq_write_reg(int reg, unsigned short data);
unsigned short irq_read_reg(int reg);

// レジスタ
#define	IRQ_STATUS						(0xE00)								// <ISR> 読むだけ。割り込みを求めているチップ
#define	IRQ_ERROR_CLEAR					(0xE00)								// <ADRERR_CLR> 書くだけ。アドレスエラーの印を消す
#define	IRQ_MASK						(0xE40)								// <IMR> 止めるチップ。1 で止める
#define	IRQ_PRIORITY0					(0xE80)								// <ILR0> 下の4つのレベルを足す
#define	IRQ_PRIORITY1					(0xEC0)								// <ILR1> 下の3つのレベルを足す

// IRQ_STATUS、IRQ_MASK
#define	IRQ_AURORA						(0x01)
#define	IRQ_SUP1						(0x02)								// HuC6270 の1番
#define	IRQ_KING						(0x04)
#define	IRQ_SUP0						(0x08)								// HuC6270 の0番
#define	IRQ_KPORT						(0x10)
#define	IRQ_EXTERNAL					(0x20)								// 拡張バス
#define	IRQ_TIMER						(0x40)
#define	IRQ_ADDRESS_ERROR				(0x80)								// IRQ_STATUS だけ
#define	IRQ_ALL							(0x7F)

// 割り込みのレベル。大きいほうが先に呼ばれる。起動したときは、チップごとに、この値になっている
#define	IRQ_LEVEL_AURORA				(15)
#define	IRQ_LEVEL_SUP1					(14)
#define	IRQ_LEVEL_KING					(13)
#define	IRQ_LEVEL_SUP0					(12)
#define	IRQ_LEVEL_KPORT					(11)
#define	IRQ_LEVEL_EXTERNAL				(10)
#define	IRQ_LEVEL_TIMER					(9)
#define	IRQ_LEVEL_MIN					(8)									// 一番低いレベル

// レベルを変えるとき。変えたら、上の IRQ_LEVEL_* は合わなくなるので、アプリで名前を付けること
// 同じレベルに2つのチップを割り当てたら、ハンドラで IRQ_STATUS を読んで見分ける
// IRQ_PRIORITY0 の値
#define	IRQ_PRIORITY_AURORA(level)		(((level) - IRQ_LEVEL_MIN) << 0)
#define	IRQ_PRIORITY_SUP1(level)		(((level) - IRQ_LEVEL_MIN) << 3)
#define	IRQ_PRIORITY_KING(level)		(((level) - IRQ_LEVEL_MIN) << 6)
#define	IRQ_PRIORITY_SUP0(level)		(((level) - IRQ_LEVEL_MIN) << 9)

// IRQ_PRIORITY1 の値
#define	IRQ_PRIORITY_KPORT(level)		(((level) - IRQ_LEVEL_MIN) << 0)
#define	IRQ_PRIORITY_EXTERNAL(level)	(((level) - IRQ_LEVEL_MIN) << 3)
#define	IRQ_PRIORITY_TIMER(level)		(((level) - IRQ_LEVEL_MIN) << 6)

#endif	// __HUZ_IRQ_H__
