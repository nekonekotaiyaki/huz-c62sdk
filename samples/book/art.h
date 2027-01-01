//--------------------------------------------------------------------------------------------------
// File		: art.h
// Desc		: スプライトの絵。1文字が1ドットで、数字がパレットの番号。0 は透明
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__BOOK_ART_H__
#define	__BOOK_ART_H__

#define	ART_H				(16)
#define	ART_LOCO_W			(32)
#define	ART_LOCO_COUNT		(4)			// 車輪の向き
#define	ART_SMOKE_W			(16)
#define	ART_SMOKE_COUNT		(4)			// 小さいものから
#define	ART_COLOR_COUNT		(10)

extern const unsigned short gArtPalette[ART_COLOR_COUNT];
extern const char *const gArtLoco[ART_LOCO_COUNT][ART_H];
extern const char *const gArtSmoke[ART_SMOKE_COUNT][ART_H];

#endif	// __BOOK_ART_H__
