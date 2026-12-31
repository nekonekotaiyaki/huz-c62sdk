//--------------------------------------------------------------------------------------------------
// File		: tick.h
// Desc		: 時計。タイマーの割り込みで、1秒に60回数える
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62_TICK_H__
#define	__C62_TICK_H__

#define	TICK_SECOND			(60)

void tickInit(void);
void tickExit(void);
int tickGet(void);

#endif	// __C62_TICK_H__
