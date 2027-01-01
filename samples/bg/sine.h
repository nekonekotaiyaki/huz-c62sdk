//--------------------------------------------------------------------------------------------------
// File		: sine.h
// Desc		: sin の表
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__BG_SINE_H__
#define	__BG_SINE_H__

#define	SINE_TURN			(1024)				// 1周
#define	SINE_ONE			(4096)				// 1.0

int sineGet(int angle);							// 角度は、何周していてもよい
int cosineGet(int angle);

#endif	// __BG_SINE_H__
