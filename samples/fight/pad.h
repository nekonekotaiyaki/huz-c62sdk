//--------------------------------------------------------------------------------------------------
// File		: pad.h
// Desc		: パッドのラッパー。押している間と、押した瞬間を分ける
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_PAD_H__
#define	__FIGHT_PAD_H__

#include <huz/kport.h>

void padInit(void);
void padUpdate(void);
int padNow(void);
int padTrigger(void);

#endif	// __FIGHT_PAD_H__
