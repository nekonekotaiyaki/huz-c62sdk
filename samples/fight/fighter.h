//--------------------------------------------------------------------------------------------------
// File		: fighter.h
// Desc		: 2頭の動き。どちらが、どちらの HuC6270 に出るかも、ここで決める
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_FIGHTER_H__
#define	__FIGHT_FIGHTER_H__

#include "anime.h"

#define	FIGHTER_COUNT		(2)
#define	FIGHTER_LIFE		(100)

// 動き。.anm の並びと同じ
#define	MOTION_IDLE			(0)
#define	MOTION_WALK			(1)
#define	MOTION_ATTACK1		(2)
#define	MOTION_ATTACK2		(3)
#define	MOTION_HURT			(4)
#define	MOTION_WIN			(5)
#define	MOTION_DOWN			(6)

// 入力。1フレーム分
#define	INPUT_LEFT			(0x01)
#define	INPUT_RIGHT			(0x02)
#define	INPUT_ATTACK1		(0x04)
#define	INPUT_ATTACK2		(0x08)

// 技
typedef struct _ATTACK {
	short frame;						// 当たるコマ
	short reach;						// 相手との距離が、これより近ければ当たる（ドット）
	short damage;
	short step;							// 当たるコマの間、前へ進む速さ（/256 ドット）
	short hitY;							// 火花を出す高さ（足元から上へ）
} ATTACK;

// 動物
typedef struct _ANIMAL {
	const char *name;
	const unsigned short *const *ssg;
	const unsigned short *frm;
	const unsigned short *anm;
	short walk;							// 歩く速さ（/256 ドット）
	ATTACK attacks[2];
} ANIMAL;

typedef struct _FIGHTER {
	const ANIMAL *animal;
	ANIME anime;
	int x;								// /256 ドット
	int push;							// 飛ばされる速さ
	int life;
	int isLeft;							// 左を向いている
	int isHit;							// この技は、もう当てた
} FIGHTER;

// 火花と土煙
typedef struct _EFFECT {
	ANIME anime;
	int x;
	int y;
	int isLive;
} EFFECT;

extern const ANIMAL gSmilodon;
extern const ANIMAL gMoa;

void fighterStart(const ANIMAL *player, const ANIMAL *enemy);	// 向かい合わせる
void fighterUpdate(int input0, int input1);		// 1フレーム進める
void fighterDraw(void);							// スプライトと舞台を作る
void fighterPose(int no, int motion);			// 勝ち負けの格好をさせる
const FIGHTER *fighterGet(int no);
int fighterFront(void);							// 今、手前にいるほう
int fighterDistance(void);						// 2頭の距離（ドット）

#endif	// __FIGHT_FIGHTER_H__
