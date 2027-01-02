//--------------------------------------------------------------------------------------------------
// File		: bar.h
// Desc		: 体力の棒
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_BAR_H__
#define	__FIGHT_BAR_H__

void barInit(void);
void barReset(void);						// いっぱいに戻す
void barDraw(int no, int life);				// 0 は左、1 は右。減った分は、少し遅れて消える

#endif	// __FIGHT_BAR_H__
