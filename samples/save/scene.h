//--------------------------------------------------------------------------------------------------
// File		: scene.h
// Desc		: 景色の絵と、歩けるところ
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__SAVE_SCENE_H__
#define	__SAVE_SCENE_H__

// 場所
#define	SCENE_ROOM			(0)
#define	SCENE_GARDEN		(1)
#define	SCENE_COUNT			(2)

// 大きさ（タイルの数）
#define	SCENE_W				(32)
#define	SCENE_H				(30)
#define	SCENE_TILE_LINES	(8)
#define	SCENE_COLOR_COUNT	(16)

typedef struct _RECT {
	short	x;
	short	y;
	short	w;
	short	h;
} RECT;

typedef struct _SCENE {
	const char				*name;							// 全角2文字
	const unsigned short	*color;
	const unsigned int		(*tile)[SCENE_TILE_LINES];
	int						tileCount;
	const unsigned char		(*map)[SCENE_W];
	const RECT				*block;							// 歩けないところ
} SCENE;

extern const SCENE gScenes[SCENE_COUNT];

#endif	// __SAVE_SCENE_H__
