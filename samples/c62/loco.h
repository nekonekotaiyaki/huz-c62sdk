//--------------------------------------------------------------------------------------------------
// File		: loco.h
// Desc		: C62 形の蒸気機関車
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62_LOCO_H__
#define	__C62_LOCO_H__

#include "math3d.h"

void locoInit(void);

// 描く。wheel は、動輪の角度（1周が ANGLE_ONE）× LOCO_WHEEL_ONE
#define	LOCO_WHEEL_ONE		(16)
void locoDraw(int x, int wheel);

// 動輪が1周で進む長さ
#define	LOCO_WHEEL_LENGTH	(CM(550))

#endif	// __C62_LOCO_H__
