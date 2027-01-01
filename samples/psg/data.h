//--------------------------------------------------------------------------------------------------
// File		: data.h
// Desc		: 曲と効果音の一覧。中身の data.c は、build.sh が作る
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__PSG_DATA_H__
#define	__PSG_DATA_H__

typedef struct _DATA {
	const char *name;					// ファイルの名前
	const unsigned char *data;			// .psg の中身
} DATA;

extern const DATA gSongs[];
extern const int gSongCount;
extern const DATA gSes[];
extern const int gSeCount;

#endif	// __PSG_DATA_H__
