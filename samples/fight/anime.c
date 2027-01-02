//--------------------------------------------------------------------------------------------------
// File		: anime.c
// Desc		: 動き（.anm）を進めて、今のフォームを決める
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "anime.h"
#include "file.h"

// 目次。動きごとに4つ
#define	MOTION_FIRST		(0)				// 最初のコマ
#define	MOTION_COUNT		(1)				// コマ数
#define	MOTION_LOOP			(2)				// 繰り返す回数。0 なら、ずっと
#define	MOTION_ENTRY		(4)

// コマ。1つに4つ
#define	FRAME_FORM			(0)
#define	FRAME_TIME			(1)
#define	FRAME_X				(2)
#define	FRAME_Y				(3)
#define	FRAME_WORDS			(4)

static const unsigned short *GetMotion(const ANIME *anime);
static const unsigned short *GetFrame(const ANIME *anime);

//--------------------------------------------------------------------------------------------------
// GetMotion
// Desc		: 今の動きの、目次の場所
// Param	: 動かすもの
// Return	: 目次
//--------------------------------------------------------------------------------------------------
static const unsigned short *GetMotion(const ANIME *anime)
{
	return (anime->file + FILE_HEAD_WORDS + anime->motion * MOTION_ENTRY);
}
//--------------------------------------------------------------------------------------------------
// GetFrame
// Desc		: 今のコマの場所
// Param	: 動かすもの
// Return	: コマ
//--------------------------------------------------------------------------------------------------
static const unsigned short *GetFrame(const ANIME *anime)
{
	const unsigned short *frames;

	frames = anime->file + FILE_HEAD_WORDS + anime->file[FILE_HEAD_COUNT] * MOTION_ENTRY;
	return (frames + (GetMotion(anime)[MOTION_FIRST] + anime->frame) * FRAME_WORDS);
}
//--------------------------------------------------------------------------------------------------
// animeStart
// Desc		: 動きを、最初から始める
// Param	: 動かすもの
//			: .anm
//			: 動きの番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
void animeStart(ANIME *anime, const unsigned short *file, int motion)
{
	anime->file = file;
	anime->motion = motion;
	anime->frame = 0;
	anime->time = 0;
	anime->loop = 0;
}
//--------------------------------------------------------------------------------------------------
// animeChange
// Desc		: 別の動きに変える。もう同じ動きなら、続ける
// Param	: 動かすもの
//			: 動きの番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
void animeChange(ANIME *anime, int motion)
{
	if (anime->motion != motion) {
		animeStart(anime, anime->file, motion);
	}
}
//--------------------------------------------------------------------------------------------------
// animeUpdate
// Desc		: 1フレーム進める。決めた回数を出し終わったら、最後のコマで止まる
// Param	: 動かすもの
// Return	: なし
//--------------------------------------------------------------------------------------------------
void animeUpdate(ANIME *anime)
{
	const unsigned short *motion;

	if (animeIsEnd(anime)) {
		return;
	}
	anime->time++;
	if (anime->time < GetFrame(anime)[FRAME_TIME]) {
		return;
	}
	motion = GetMotion(anime);
	anime->time = 0;
	anime->frame++;
	if (anime->frame == motion[MOTION_COUNT]) {
		if (motion[MOTION_LOOP] != 0) {
			anime->loop++;
		}
		anime->frame = animeIsEnd(anime) ? (anime->frame - 1) : 0;
	}
}
//--------------------------------------------------------------------------------------------------
// animeForm
// Desc		: 今のフォーム
// Param	: 動かすもの
// Return	: .frm の中の番号
//--------------------------------------------------------------------------------------------------
int animeForm(const ANIME *anime)
{
	return (GetFrame(anime)[FRAME_FORM]);
}
//--------------------------------------------------------------------------------------------------
// animeX
// Desc		: 今のコマの、ずらす量
// Param	: 動かすもの
// Return	: X
//--------------------------------------------------------------------------------------------------
int animeX(const ANIME *anime)
{
	return ((short)GetFrame(anime)[FRAME_X]);
}
//--------------------------------------------------------------------------------------------------
// animeY
// Desc		: 今のコマの、ずらす量
// Param	: 動かすもの
// Return	: Y
//--------------------------------------------------------------------------------------------------
int animeY(const ANIME *anime)
{
	return ((short)GetFrame(anime)[FRAME_Y]);
}
//--------------------------------------------------------------------------------------------------
// animeIsEnd
// Desc		: 決めた回数を、出し終わったか
// Param	: 動かすもの
// Return	: 終わったら 1。ずっと繰り返す動きなら、いつも 0
//--------------------------------------------------------------------------------------------------
int animeIsEnd(const ANIME *anime)
{
	int loop;

	loop = GetMotion(anime)[MOTION_LOOP];
	return ((loop != 0) && (anime->loop >= loop));
}
