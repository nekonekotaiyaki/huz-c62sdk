//--------------------------------------------------------------------------------------------------
// File		: art.h
// Desc		: 絵
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__CAT_ART_H__
#define	__CAT_ART_H__

// 猫（32x32）
#define	ART_CAT_SIZE		(32)
#define	ART_CAT_WALK0		(0)
#define	ART_CAT_WALK1		(1)
#define	ART_CAT_HAPPY		(2)
#define	ART_CAT_COUNT		(3)

// 魚とハート（16x16）
#define	ART_ITEM_SIZE		(16)

// スプライトのパレット
#define	ART_PALETTE_CAT		(0)
#define	ART_PALETTE_FISH	(1)
#define	ART_PALETTE_GOLD	(2)
#define	ART_PALETTE_HEART	(3)
#define	ART_PALETTE_COUNT	(4)

// 景色（タイルの数）
#define	ART_SCENE_W			(32)
#define	ART_SCENE_H			(30)
#define	ART_SKY_COUNT		(9)
#define	ART_COLOR_COUNT		(10)

// 字
#define	ART_FONT_FIRST		(0x20)
#define	ART_FONT_COUNT		(64)

// タイル（8x8）。配列の終わりは、dots が 0
typedef struct _ARTTILE {
	char		name;		// 景色の中での文字
	const char	*dots;
} ARTTILE;

extern const char *const gArtCat[ART_CAT_COUNT];
extern const char gArtFish[];
extern const char gArtHeart[];
extern const unsigned short gArtSpritePalette[ART_PALETTE_COUNT][16];
extern const ARTTILE gArtTiles[];
extern const char *const gArtScene[ART_SCENE_H];
extern const unsigned char gArtSceneSky[ART_SCENE_H];
extern const char *const gArtCloud[ART_SCENE_H];
extern const unsigned short gArtSky[ART_SKY_COUNT];
extern const unsigned short gArtSceneColor[ART_COLOR_COUNT];
extern const unsigned short gArtCloudColor[2];
extern const unsigned char gArtFont[ART_FONT_COUNT][7];

int artDot(char c);

#endif	// __CAT_ART_H__
