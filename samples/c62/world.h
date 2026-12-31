//--------------------------------------------------------------------------------------------------
// File		: world.h
// Desc		: 線路と、まわりの景色。駅、電柱、木
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62_WORLD_H__
#define	__C62_WORLD_H__

#define	WORLD_STOP_COUNT	(5)				// 止まる駅の数

void worldInit(void);

// 停止位置。0 は出発する駅で、1 から WORLD_STOP_COUNT までが、止まる駅
int worldStop(int no);

// 描く。origin は、画面の X = 0 にする場所
void worldDraw(int origin);

#endif	// __C62_WORLD_H__
