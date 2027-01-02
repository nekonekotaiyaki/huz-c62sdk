//--------------------------------------------------------------------------------------------------
// File		: stage.h
// Desc		: 舞台。夕暮れの草原
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_STAGE_H__
#define	__FIGHT_STAGE_H__

#define	STAGE_WIDTH			(512)
#define	STAGE_GROUND		(208)		// 足元の線

void stageInit(void);
void stageDraw(int camera, int shake);		// 次の画面の表を作る。camera は画面の左端、shake は上へずらすドット数

#endif	// __FIGHT_STAGE_H__
