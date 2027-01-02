//--------------------------------------------------------------------------------------------------
// File		: bird.c
// Desc		: モア1羽。どう動くかと、どの動きを見せるか
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "bird.h"

#define	FINE_BITS			(8)			// 位置と角度を、細かく持つ
#define	WALK_SPEED			(68)		// 1/60 秒に進む長さ。歩きの動きの、足が地面を蹴る速さに合わせてある
#define	RUN_SPEED			(205)
#define	TURN_SPEED			(0x0140)	// 1/60 秒に回る角度
#define	FADE				(10)		// 動きから動きへ移る時間
#define	FIELD				(HUZX3D_CM(450) << FINE_BITS)	// 歩ける広さ
#define	BODY_BONE			"Head"

enum {
	STATE_STAND,
	STATE_WALK,
	STATE_RUN,
	STATE_PECK,
	STATE_COUNT
};

// build.sh が、ファイルから作る（data.c）
extern const unsigned short gMoaAmdl[];
extern const unsigned short gMoaStand[];
extern const unsigned short gMoaWalk[];
extern const unsigned short gMoaRun[];
extern const unsigned short gMoaPeck[];

static const unsigned short *const sMotions[STATE_COUNT] = { gMoaStand, gMoaWalk, gMoaRun, gMoaPeck };
static unsigned int sRandom = 1;

static int Random(int range);
static int Limit(int value);
static void SetState(BIRD *bird, int state);

//--------------------------------------------------------------------------------------------------
// Random
// Desc		: でたらめな数を作る
// Param	: 範囲
// Return	: 0〜範囲 - 1
//--------------------------------------------------------------------------------------------------
static int Random(int range)
{
	sRandom = sRandom * 1103515245 + 12345;
	return ((int)((sRandom >> 16) & 0x7FFF) % range);
}
//--------------------------------------------------------------------------------------------------
// Limit
// Desc		: 歩ける広さの中に収める
// Param	: 位置
// Return	: 位置
//--------------------------------------------------------------------------------------------------
static int Limit(int value)
{
	return ((value > FIELD) ? FIELD : ((value < -FIELD) ? -FIELD : value));
}
//--------------------------------------------------------------------------------------------------
// SetState
// Desc		: 見せる動きを変える。同じなら、何もしない
// Param	: モア
//			: STATE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SetState(BIRD *bird, int state)
{
	if (bird->state != state) {
		bird->state = state;
		huzx3dPlayAnimation(bird->ctrl, sMotions[state], (state == STATE_PECK) ? HUZX3D_ONCE : HUZX3D_LOOP, FADE);
	}
}
//--------------------------------------------------------------------------------------------------
// birdCreate
// Desc		: モアを作る
// Param	: 出力先
//			: 材質の並び（体、首、足、目）
//			: 置く場所の X
//			: Z
//			: 向き
// Return	: 0=成功
//			: 負の数=メモリが足りない
//--------------------------------------------------------------------------------------------------
int birdCreate(BIRD *bird, HUZX3DMATERIAL *const *materials, int x, int z, int angle)
{
	int i;

	bird->model = huzx3dCreateModel(gMoaAmdl);
	if (bird->model == 0) {
		return (-1);
	}
	bird->ctrl = huzx3dCreateAnimController(bird->model);
	if (bird->ctrl == 0) {
		return (-1);
	}
	for (i = 0; i < 4; i++) {
		huzx3dSetMaterial(bird->model, i, materials[i]);
	}
	bird->head = huzx3dGetBone(bird->model, BODY_BONE);
	bird->x = x << FINE_BITS;
	bird->z = z << FINE_BITS;
	bird->angle = angle << FINE_BITS;
	bird->think = 0;
	bird->want = 0;
	bird->state = STATE_STAND;
	huzx3dPlayAnimation(bird->ctrl, sMotions[STATE_STAND], HUZX3D_LOOP, 0);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// birdUpdate
// Desc		: 1枚分、動かす
// Param	: モア
//			: したいこと（BIRD_*）
//			: 進める時間（1秒が 60）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void birdUpdate(BIRD *bird, int want, int ticks)
{
	HUZX3DMATRIX world;
	int speed;
	int angle;

	if ((bird->state != STATE_PECK) || huzx3dIsAnimationEnd(bird->ctrl)) {		// つつき終わるまでは、何もできない
		if ((want & BIRD_LEFT) != 0) {
			bird->angle += TURN_SPEED * ticks;
		}
		if ((want & BIRD_RIGHT) != 0) {
			bird->angle -= TURN_SPEED * ticks;
		}
		speed = 0;
		if ((want & BIRD_PECK) != 0) {
			bird->state = STATE_STAND;			// 続けてつつけるように
			SetState(bird, STATE_PECK);
		}
		else if ((want & BIRD_GO) != 0) {
			speed = ((want & BIRD_RUN) != 0) ? RUN_SPEED : WALK_SPEED;
			SetState(bird, ((want & BIRD_RUN) != 0) ? STATE_RUN : STATE_WALK);
		}
		else {
			SetState(bird, ((want & (BIRD_LEFT | BIRD_RIGHT)) != 0) ? STATE_WALK : STATE_STAND);
		}
		angle = bird->angle >> FINE_BITS;
		bird->x = Limit(bird->x + ((huzx3dSin(angle) * speed * ticks) >> (12 - FINE_BITS)));
		bird->z = Limit(bird->z + ((huzx3dCos(angle) * speed * ticks) >> (12 - FINE_BITS)));
	}
	huzx3dAdvance(bird->ctrl, ticks);

	huzx3dMatrixRotateY(&world, bird->angle >> FINE_BITS);
	world.t[0] = bird->x >> FINE_BITS;
	world.t[2] = bird->z >> FINE_BITS;
	huzx3dSetWorld(bird->model, &world);
}
//--------------------------------------------------------------------------------------------------
// birdThink
// Desc		: 何をしたいか、自分で決める
// Param	: モア
//			: 進んだ時間
// Return	: BIRD_*
//--------------------------------------------------------------------------------------------------
int birdThink(BIRD *bird, int ticks)
{
	static const unsigned char sWants[] = {
		0, 0, BIRD_PECK, BIRD_GO, BIRD_GO, BIRD_GO | BIRD_LEFT, BIRD_GO | BIRD_RIGHT, BIRD_GO | BIRD_RUN | BIRD_LEFT, BIRD_GO | BIRD_RUN | BIRD_RIGHT,
	};

	bird->think -= ticks;
	if (bird->think <= 0) {
		bird->think = 40 + Random(80);
		bird->want = sWants[Random(sizeof(sWants))];
	}
	return (bird->want);
}
