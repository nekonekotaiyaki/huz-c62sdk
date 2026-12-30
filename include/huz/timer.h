//--------------------------------------------------------------------------------------------------
// File		: timer.h
// Desc		: タイマー（1個）
// TIMER_PERIOD の値から1ずつ減っていき、終わると TIMER_DONE が立って、また最初から数える
// 名前の後ろの < > は、マニュアルでの呼び名
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_TIMER_H__
#define	__HUZ_TIMER_H__

void timer_write_reg(int reg, unsigned short data);
unsigned short timer_read_reg(int reg);

// レジスタ
#define	TIMER_CONTROL			(0xF00)								// <TCR>
#define	TIMER_PERIOD			(0xF80)								// <TMR> 数える数。1つは、約 0.698 マイクロ秒
#define	TIMER_COUNT				(0xFC0)								// <DWC> 読むだけ。今の値

// TIMER_CONTROL
#define	TIMER_IRQ_ENABLE		(0x01)								// <TIEN>
#define	TIMER_RUN				(0x02)								// <TCE> 0 から 1 にすると、最初から数える
#define	TIMER_DONE				(0x04)								// <TIREQ> 終わった印。割り込みのハンドラでは、これを書かずに TIMER_CONTROL に書いて、消す

// 時間から TIMER_PERIOD の値を作る（45000 マイクロ秒まで）
#define	TIMER_MICROSECONDS(us)	(((unsigned long)(us) * 63) / 44)

#endif	// __HUZ_TIMER_H__
