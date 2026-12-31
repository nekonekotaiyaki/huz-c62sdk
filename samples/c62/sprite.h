//--------------------------------------------------------------------------------------------------
// File		: sprite.h
// Desc		: HuC6273 のスプライトのラッパー。字と煙
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62_SPRITE_H__
#define	__C62_SPRITE_H__

// 字の色
#define	TEXT_WHITE			(0)
#define	TEXT_YELLOW			(1)
#define	TEXT_COLOR_COUNT	(2)

// 煙
#define	PUFF_DARK			(0)			// 石炭の煙
#define	PUFF_WHITE			(1)			// 蒸気
#define	PUFF_KIND_COUNT		(2)
#define	PUFF_THIN_COUNT		(3)			// 薄さ。0 が一番濃い

void spriteInit(void);

// 足す。spriteDraw で描くまで、たまっていく。あとに足したほうが手前
void spriteText(int x, int y, const char *text, int color, int scale);
void spritePuff(int x, int y, int size, int z, int kind, int thin);

// たまったものを描く。3D を描き終わってから呼ぶこと
void spriteDraw(void);

#endif	// __C62_SPRITE_H__
