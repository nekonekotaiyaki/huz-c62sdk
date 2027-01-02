//--------------------------------------------------------------------------------------------------
// File		: brain.c
// Desc		: 相手の考え。少しの間だけ続けることを、乱数で選ぶ。人と同じ入力を出すだけで、ずるはしない
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "brain.h"
#include "fighter.h"

#define	NEAR				(96)			// 技の届く距離
#define	FAR					(150)
#define	REST_TIME			(40)			// 技のあと、何もしない時間の上限

static unsigned int sRandom;
static int sTime;							// 今していることを、続ける残りのフレーム数
static int sInput;

static int Random(int count);

//--------------------------------------------------------------------------------------------------
// Random
// Desc		: 乱数
// Param	: いくつのうちから選ぶか
// Return	: 0〜（数 - 1）
//--------------------------------------------------------------------------------------------------
static int Random(int count)
{
	sRandom = sRandom * 1103515245 + 12345;
	return ((int)((sRandom >> 16) & 0x7FFF) % count);
}
//--------------------------------------------------------------------------------------------------
// brainInit
// Desc		: 使えるようにする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void brainInit(void)
{
	sRandom = 20270102;
	sTime = 0;
	sInput = 0;
}
//--------------------------------------------------------------------------------------------------
// brainThink
// Desc		: その1頭の、このフレームの入力を決める
// Param	: 番号
// Return	: INPUT_*
//--------------------------------------------------------------------------------------------------
int brainThink(int no)
{
	int forward;
	int backward;
	int choice;

	sTime--;
	if (sTime > 0) {
		return (sInput & (INPUT_LEFT | INPUT_RIGHT));		// 技のボタンは、押した瞬間だけ
	}
	forward = (fighterGet(no)->x > fighterGet(no ^ 1)->x) ? INPUT_LEFT : INPUT_RIGHT;
	backward = forward ^ (INPUT_LEFT | INPUT_RIGHT);
	choice = Random(100);
	if (fighterDistance() > NEAR) {
		sInput = (choice < 70) ? forward : (((choice < 82) && (fighterDistance() < FAR)) ? backward : 0);
		sTime = 8 + Random(16);
	}
	else if (choice < 55) {
		sInput = (choice < 28) ? INPUT_ATTACK1 : INPUT_ATTACK2;
		sTime = 24 + Random(REST_TIME);
	}
	else {
		sInput = (choice < 85) ? backward : 0;
		sTime = 10 + Random(14);
	}
	return (sInput);
}
