//--------------------------------------------------------------------------------------------------
// File		: animation.c
// Desc		: アニメーションコントローラー。modelconv が作る .amot
//			: 割り算と平方根は使わない。キーの間の長さの逆数は、キーに入っている。向きは、まっすぐ混ぜるだけで、長さを1に直さない（ずれが見えないように、modelconv がキーを打っている）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "x3d.h"

// 見出し（16bit ずつ数えた場所）。並びは、huz-c62tool の README の「.amot」
#define	AMOT_TRACKS			(2)
#define	AMOT_LENGTH			(3)
#define	AMOT_ROTATES		(4)				// 回転のキーの数（32bit）

// ボーン1つ分の目次
#define	TRACK_BONE			(0)
#define	TRACK_ROTATES		(1)				// キーの数
#define	TRACK_MOVES			(2)
#define	TRACK_ROTATE_FIRST	(4)				// 最初のキーの番号（32bit）
#define	TRACK_MOVE_FIRST	(6)
#define	TRACK_WORDS			(8)

// キー。時刻、次のキーまでの長さの逆数（1.0 が 32768）、値
#define	KEY_TIME			(0)
#define	KEY_RATE			(1)
#define	KEY_VALUE			(2)
#define	ROTATE_WORDS		(6)
#define	MOVE_WORDS			(8)
#define	RATE_BITS			(15)
#define	LENGTH_BITS			(FILE_METER_BITS - ONE_BITS)

#define	TIME_BITS			(ONE_BITS)		// 遅い再生でも進むように、時刻は細かく持つ

struct _HUZX3DANIMCTRL {
	HUZX3DMODEL				*model;
	const unsigned short	*file;			// 0 なら、止まっている
	const unsigned short	*rotates;
	const unsigned short	*moves;
	int						mode;
	int						time;			// 1秒が 60 << TIME_BITS
	int						speed;
	int						fade;			// 移り終わるまでの残り。0 なら、移っていない
	int						fadeRate;		// 移る時間の逆数（1.0 が 32768）
	POSE					*rest;			// 休みの姿勢。動きにないボーンは、これになる
	POSE					*now;			// 今の姿勢
	POSE					*from;			// 移り始めたときの姿勢
};

static const unsigned short *FindKey(const unsigned short *key, int count, int words, int time);
static void Sample(HUZX3DANIMCTRL *ctrl, int time);
static void Blend(POSE *pose, const POSE *from, int rate);

//--------------------------------------------------------------------------------------------------
// FindKey
// Desc		: 時刻の直前のキーを、半分ずつに絞って探す
// Param	: 最初のキー
//			: キーの数
//			: キー1つの大きさ
//			: 時刻
// Return	: キー
//--------------------------------------------------------------------------------------------------
static const unsigned short *FindKey(const unsigned short *key, int count, int words, int time)
{
	int half;

	while (count > 1) {
		half = count >> 1;
		if (key[half * words + KEY_TIME] <= time) {
			key += half * words;
			count -= half;
		}
		else {
			count = half;
		}
	}
	return (key);
}
//--------------------------------------------------------------------------------------------------
// Sample
// Desc		: 動きの、ある時刻の姿勢を求めて、now に入れる
// Param	: アニメーションコントローラー
//			: 時刻（1秒が 60）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Sample(HUZX3DANIMCTRL *ctrl, int time)
{
	const unsigned short *track;
	const unsigned short *key;
	POSE *pose;
	int count;
	int rate;
	int from;
	int i;
	int j;

	count = ctrl->model->mesh->boneCount;
	for (i = 0; i < count; i++) {
		ctrl->now[i] = ctrl->rest[i];
	}
	if (ctrl->file == 0) {
		return;
	}

	track = ctrl->file + FILE_HEAD_WORDS;
	for (i = 0; i < ctrl->file[AMOT_TRACKS]; i++) {
		pose = &ctrl->now[track[TRACK_BONE]];
		if (track[TRACK_ROTATES] != 0) {
			key = FindKey(ctrl->rotates + huzx3dReadInt(track + TRACK_ROTATE_FIRST) * ROTATE_WORDS, track[TRACK_ROTATES], ROTATE_WORDS, time);
			rate = (time - key[KEY_TIME]) * key[KEY_RATE];
			key += KEY_VALUE;
			for (j = 0; j < 4; j++) {
				from = (short)key[j];
				if (rate != 0) {				// 最後のキーでは、いつも 0
					from += (((short)key[ROTATE_WORDS + j] - from) * rate) >> RATE_BITS;
				}
				pose->q[j] = from;
			}
		}
		if (track[TRACK_MOVES] != 0) {
			key = FindKey(ctrl->moves + huzx3dReadInt(track + TRACK_MOVE_FIRST) * MOVE_WORDS, track[TRACK_MOVES], MOVE_WORDS, time);
			rate = (time - key[KEY_TIME]) * key[KEY_RATE];
			key += KEY_VALUE;
			for (j = 0; j < 3; j++) {
				from = huzx3dReadInt(key + j * 2) >> LENGTH_BITS;
				if (rate != 0) {
					from += (((huzx3dReadInt(key + MOVE_WORDS + j * 2) >> LENGTH_BITS) - from) * rate) >> RATE_BITS;
				}
				pose->t[j] = from;
			}
		}
		track += TRACK_WORDS;
	}
}
//--------------------------------------------------------------------------------------------------
// Blend
// Desc		: 移り始めの姿勢と混ぜる
//			: 別の動きどうしは、向きが大きく違うので、長さが1より短くなる。平方根の代わりに、q × (3 - 長さの2乗) ÷ 2 で、1に近づける
// Param	: 新しい姿勢。混ぜた結果も、ここに入る
//			: 移り始めの姿勢
//			: 新しいほうの割合（1.0 が 32768）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Blend(POSE *pose, const POSE *from, int rate)
{
	int q[4];
	int sign;
	int size;
	int i;

	// 逆の符号は、同じ向き。近いほうへ回るように、そろえる
	size = 0;
	for (i = 0; i < 4; i++) {
		size += (pose->q[i] * from->q[i]) >> RATE_BITS;
	}
	sign = (size < 0) ? -1 : 1;

	size = 0;
	for (i = 0; i < 4; i++) {
		q[i] = from->q[i] + (((pose->q[i] * sign - from->q[i]) * rate) >> RATE_BITS);
		size += (q[i] * q[i]) >> RATE_BITS;
	}
	size = (3 * 32768 - size) >> 1;
	for (i = 0; i < 4; i++) {
		q[i] = (q[i] * (size >> 1)) >> (RATE_BITS - 1);
		pose->q[i] = (q[i] > 32767) ? 32767 : ((q[i] < -32767) ? -32767 : q[i]);
	}
	for (i = 0; i < 3; i++) {
		pose->t[i] = from->t[i] + (((pose->t[i] - from->t[i]) * rate) >> RATE_BITS);
	}
}
//--------------------------------------------------------------------------------------------------
// huzx3dCreateAnimController
// Desc		: アニメーションコントローラーを作る。休みの姿勢で止まっている
// Param	: モデル
// Return	: アニメーションコントローラー。ヒープが足りなければ 0
//--------------------------------------------------------------------------------------------------
HUZX3DANIMCTRL *huzx3dCreateAnimController(HUZX3DMODEL *model)
{
	HUZX3DANIMCTRL *ctrl;
	int count;
	int i;

	count = model->mesh->boneCount;
	ctrl = (HUZX3DANIMCTRL *)huzx3dAlloc(sizeof(HUZX3DANIMCTRL));
	if (ctrl == 0) {
		return (0);
	}
	ctrl->rest = (POSE *)huzx3dAlloc(count * sizeof(POSE));
	ctrl->now = (POSE *)huzx3dAlloc(count * sizeof(POSE));
	ctrl->from = (POSE *)huzx3dAlloc(count * sizeof(POSE));
	if ((ctrl->rest == 0) || (ctrl->now == 0) || (ctrl->from == 0)) {
		return (0);
	}
	ctrl->model = model;
	ctrl->speed = HUZX3D_ONE;
	for (i = 0; i < count; i++) {
		huzx3dReadBone(&ctrl->rest[i], model->mesh->bones + i * BONE_WORDS);
		ctrl->now[i] = ctrl->rest[i];
	}
	return (ctrl);
}
//--------------------------------------------------------------------------------------------------
// huzx3dPlayAnimation
// Desc		: 動きを始める。同じ動きを渡しても、始めからになる
//			: 移っている途中で別の動きにしても、そのときの姿勢から、なめらかに移る
// Param	: アニメーションコントローラー
//			: .amot（0 なら、休みの姿勢）
//			: HUZX3D_LOOP か HUZX3D_ONCE
//			: 今の姿勢から移る時間（1秒が 60）。0 ならすぐ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dPlayAnimation(HUZX3DANIMCTRL *ctrl, const unsigned short *amot, int mode, int fade)
{
	int i;

	ctrl->file = amot;
	ctrl->mode = mode;
	ctrl->time = 0;
	ctrl->fade = fade << TIME_BITS;
	if (fade > 0) {
		ctrl->fadeRate = (1 << RATE_BITS) / fade;
		for (i = 0; i < ctrl->model->mesh->boneCount; i++) {
			ctrl->from[i] = ctrl->now[i];
		}
	}
	if (amot != 0) {
		ctrl->rotates = amot + FILE_HEAD_WORDS + amot[AMOT_TRACKS] * TRACK_WORDS;
		i = huzx3dReadInt(amot + AMOT_ROTATES) * ROTATE_WORDS;
		ctrl->moves = ctrl->rotates + ((i + 1) & ~1);			// 4バイトの境目から始まる
	}
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetAnimationSpeed
// Desc		: 再生の速さを決める
// Param	: アニメーションコントローラー
//			: HUZX3D_ONE が等倍。0 なら止まる。負の数は使えない
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetAnimationSpeed(HUZX3DANIMCTRL *ctrl, int speed)
{
	ctrl->speed = speed;
}
//--------------------------------------------------------------------------------------------------
// huzx3dIsAnimationEnd
// Desc		: 動きが終わったかを調べる
// Param	: アニメーションコントローラー
// Return	: HUZX3D_ONCE の動きが終わっていれば 1
//--------------------------------------------------------------------------------------------------
int huzx3dIsAnimationEnd(const HUZX3DANIMCTRL *ctrl)
{
	return ((ctrl->file != 0) && (ctrl->mode == HUZX3D_ONCE) && ((ctrl->time >> TIME_BITS) >= ctrl->file[AMOT_LENGTH]));
}
//--------------------------------------------------------------------------------------------------
// huzx3dAdvance
// Desc		: 時間を進めて、モデルの姿勢を決める
// Param	: アニメーションコントローラー
//			: 進める時間（1秒が 60）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dAdvance(HUZX3DANIMCTRL *ctrl, int ticks)
{
	HUZX3DMODEL *model;
	int length;
	int rate;
	int i;

	model = ctrl->model;
	if (ctrl->file != 0) {
		length = ctrl->file[AMOT_LENGTH] << TIME_BITS;
		ctrl->time += ticks * ctrl->speed;
		if (ctrl->time >= length) {
			if ((ctrl->mode == HUZX3D_ONCE) || (length == 0)) {
				ctrl->time = length;
			}
			else {
				while (ctrl->time >= length) {
					ctrl->time -= length;
				}
			}
		}
	}
	Sample(ctrl, ctrl->time >> TIME_BITS);

	// 移る速さは、再生の速さに関わらない
	ctrl->fade -= ticks << TIME_BITS;
	if (ctrl->fade > 0) {
		rate = (1 << RATE_BITS) - (ctrl->fade >> TIME_BITS) * ctrl->fadeRate;
		for (i = 0; i < model->mesh->boneCount; i++) {
			Blend(&ctrl->now[i], &ctrl->from[i], rate);
		}
	}
	else {
		ctrl->fade = 0;
	}
	for (i = 0; i < model->mesh->boneCount; i++) {
		huzx3dSetLocal(&model->local[i], &ctrl->now[i]);
	}
	huzx3dUpdatePose(model);
}
