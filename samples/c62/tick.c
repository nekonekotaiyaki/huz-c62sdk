//--------------------------------------------------------------------------------------------------
// File		: tick.c
// Desc		: 時計。タイマーの割り込みで、1秒に60回数える
//			: 3D は、描く量で1枚の時間が変わる。ゲームの進みと音は、これを使って、いつも同じ速さにする
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include <huz/timer.h>
#include "sound.h"
#include "tick.h"

static volatile int sTick;

//--------------------------------------------------------------------------------------------------
// OnTimer
// Desc		: タイマーの割り込み。数えて、音を進める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void interrupt OnTimer(void)
{
	IRQ_SAVE;

	timer_write_reg(TIMER_CONTROL, TIMER_RUN | TIMER_IRQ_ENABLE);		// 終わった印を消す
	sTick++;
	soundTick();
}
//--------------------------------------------------------------------------------------------------
// tickInit
// Desc		: 数え始める。soundInit のあとに呼ぶこと
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void tickInit(void)
{
	sTick = 0;
	irq_write_reg(IRQ_MASK, IRQ_ALL);
	irq_set_handler(IRQ_LEVEL_TIMER, OnTimer);
	timer_write_reg(TIMER_CONTROL, 0);
	timer_write_reg(TIMER_PERIOD, TIMER_MICROSECONDS(1000000 / TICK_SECOND));
	timer_write_reg(TIMER_CONTROL, TIMER_RUN | TIMER_IRQ_ENABLE);
	irq_set_level(IRQ_LEVEL_MIN);
	irq_write_reg(IRQ_MASK, IRQ_ALL & ~IRQ_TIMER);
	irq_enable();
}
//--------------------------------------------------------------------------------------------------
// tickExit
// Desc		: 止める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void tickExit(void)
{
	irq_disable();
	irq_write_reg(IRQ_MASK, IRQ_ALL);
	timer_write_reg(TIMER_CONTROL, 0);
}
//--------------------------------------------------------------------------------------------------
// tickGet
// Desc		: 数えた回数を返す
// Param	: なし
// Return	: 始めてからの回数
//--------------------------------------------------------------------------------------------------
int tickGet(void)
{
	return (sTick);
}
