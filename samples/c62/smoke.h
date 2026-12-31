//--------------------------------------------------------------------------------------------------
// File		: smoke.h
// Desc		: 煙突の煙と、蒸気
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62_SMOKE_H__
#define	__C62_SMOKE_H__

void smokeInit(void);
void smokeAdd(int x, int y, int z, int kind);		// kind は PUFF_*
void smokeUpdate(int ticks);
void smokeDraw(int origin);							// origin は、画面の X = 0 にする場所

#endif	// __C62_SMOKE_H__
