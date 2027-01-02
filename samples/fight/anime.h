//--------------------------------------------------------------------------------------------------
// File		: anime.h
// Desc		: 動き（.anm）を進めて、今のフォームを決める
//			: 動かすものごとに、ANIME を1つ持つ
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_ANIME_H__
#define	__FIGHT_ANIME_H__

typedef struct {
	const unsigned short	*file;		// .anm
	int						motion;		// 動きの番号
	int						frame;		// 今のコマ
	int						time;		// そのコマを出してからのフレーム数
	int						loop;		// 終わりまで出した回数
} ANIME;

void animeStart(ANIME *anime, const unsigned short *file, int motion);
void animeChange(ANIME *anime, int motion);
void animeUpdate(ANIME *anime);
int animeForm(const ANIME *anime);
int animeX(const ANIME *anime);
int animeY(const ANIME *anime);
int animeIsEnd(const ANIME *anime);

#endif	// __FIGHT_ANIME_H__
