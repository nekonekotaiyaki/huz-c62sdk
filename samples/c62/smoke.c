//--------------------------------------------------------------------------------------------------
// File		: smoke.c
// Desc		: 煙突の煙と、蒸気。1つずつが、上がりながら広がって、薄くなって消える
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "math3d.h"
#include "smoke.h"
#include "sprite.h"
#include "view.h"

#define	SMOKE_MAX			(12)
#define	LIFE				(84)			// 消えるまでの時間（tick）
#define	RISE				(CM(9))			// 1tick で上がる高さ。だんだん遅くなる
#define	RADIUS_START		(CM(50))
#define	RADIUS_GROW			(CM(3))			// 1tick で広がる量

typedef struct _SMOKE {
	int		life;			// 残りの時間。0 なら、空いている
	int		kind;
	int		x;
	int		y;
	int		z;
} SMOKE;

static SMOKE sSmoke[SMOKE_MAX];
static int sNext;			// 次に使うところ。いっぱいなら、一番古いものが消える

//--------------------------------------------------------------------------------------------------
// smokeInit
// Desc		: 煙を全部消す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void smokeInit(void)
{
	int i;

	for (i = 0; i < SMOKE_MAX; i++) {
		sSmoke[i].life = 0;
	}
	sNext = 0;
}
//--------------------------------------------------------------------------------------------------
// smokeAdd
// Desc		: 煙を1つ出す
// Param	: 場所の X
//			: Y
//			: Z
//			: PUFF_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
void smokeAdd(int x, int y, int z, int kind)
{
	SMOKE *smoke;

	smoke = &sSmoke[sNext];
	sNext = (sNext + 1) % SMOKE_MAX;
	smoke->life = LIFE;
	smoke->kind = kind;
	smoke->x = x;
	smoke->y = y;
	smoke->z = z + ((sNext * 5) % 7 - 3) * CM(12);		// まっすぐ並ばないように、少しずらす
}
//--------------------------------------------------------------------------------------------------
// smokeUpdate
// Desc		: 煙を動かす
// Param	: 進める時間（tick）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void smokeUpdate(int ticks)
{
	SMOKE *smoke;
	int i;

	for (i = 0; i < SMOKE_MAX; i++) {
		smoke = &sSmoke[i];
		if (smoke->life > 0) {
			smoke->y += RISE * ticks * smoke->life / LIFE;
			smoke->life -= ticks;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// smokeDraw
// Desc		: 煙を描く。古いものから描くので、新しいものが手前
// Param	: 画面の X = 0 にする場所
// Return	: なし
//--------------------------------------------------------------------------------------------------
void smokeDraw(int origin)
{
	SMOKE *smoke;
	POINT point;
	int age;
	int i;

	for (i = 0; i < SMOKE_MAX; i++) {
		smoke = &sSmoke[(sNext + i) % SMOKE_MAX];
		if ((smoke->life > 0) && viewProject(&point, smoke->x - origin, smoke->y, smoke->z)) {
			age = LIFE - smoke->life;
			spritePuff(point.x, point.y, (RADIUS_START + RADIUS_GROW * age) * 2 * SCREEN_W / point.distance, point.z,
				smoke->kind, age * PUFF_THIN_COUNT / (LIFE + 1));
		}
	}
}
