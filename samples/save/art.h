//--------------------------------------------------------------------------------------------------
// File		: art.h
// Desc		: 猫と魚の絵
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__SAVE_ART_H__
#define	__SAVE_ART_H__

// 猫（32x32）
#define	ART_CAT_SIZE		(32)
#define	ART_CAT_WALK0		(0)
#define	ART_CAT_WALK1		(1)
#define	ART_CAT_HAPPY		(2)
#define	ART_CAT_COUNT		(3)

// 魚（16x16）
#define	ART_FISH_SIZE		(16)

// スプライトのパレット
#define	ART_PALETTE_CAT		(0)
#define	ART_PALETTE_FISH	(1)
#define	ART_PALETTE_COUNT	(2)

extern const char *const gArtCat[ART_CAT_COUNT];
extern const char gArtFish[];
extern const unsigned short gArtSpritePalette[ART_PALETTE_COUNT][16];

int artDot(char c);

#endif	// __SAVE_ART_H__
