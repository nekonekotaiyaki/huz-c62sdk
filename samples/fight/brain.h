//--------------------------------------------------------------------------------------------------
// File		: brain.h
// Desc		: 相手の考え
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_BRAIN_H__
#define	__FIGHT_BRAIN_H__

void brainInit(void);
int brainThink(int no);			// その1頭の、このフレームの入力（INPUT_*）を決める

#endif	// __FIGHT_BRAIN_H__
