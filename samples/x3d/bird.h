//--------------------------------------------------------------------------------------------------
// File		: bird.h
// Desc		: モア1羽。どう動くかと、どの動きを見せるか
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__X3D_BIRD_H__
#define	__X3D_BIRD_H__

#include <huzx/huzx3d.h>

// したいこと。組み合わせて使う
#define	BIRD_LEFT			(0x01)
#define	BIRD_RIGHT			(0x02)
#define	BIRD_GO				(0x04)
#define	BIRD_RUN			(0x08)		// BIRD_GO と一緒に使う
#define	BIRD_PECK			(0x10)

typedef struct _BIRD {
	HUZX3DMODEL		*model;
	HUZX3DANIMCTRL	*ctrl;
	int				head;				// 頭のボーンの番号
	int				state;
	int				x;					// 1m が 4096 << 8
	int				z;
	int				angle;				// 1周が 256 << 8
	int				think;				// 次に考えるまでの時間
	int				want;
} BIRD;

int birdCreate(BIRD *bird, HUZX3DMATERIAL *const *materials, int x, int z, int angle);
void birdUpdate(BIRD *bird, int want, int ticks);
int birdThink(BIRD *bird, int ticks);

#endif	// __X3D_BIRD_H__
