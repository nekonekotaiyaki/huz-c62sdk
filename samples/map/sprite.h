//--------------------------------------------------------------------------------------------------
// File		: sprite.h
// Desc		: スプライトの表を作る。フォーム（.frm）は、番号を1つ渡すだけで、何枚でもまとめて置ける
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__MAP_SPRITE_H__
#define	__MAP_SPRITE_H__

#define	SPRITE_PATTERN(address)	((address) >> 5)	// VRAM のアドレスから、表に書く番号
#define	SPRITE_32X16			(0x0100)

void spriteBegin(void);
void spriteAdd(int x, int y, int pattern, int attribute);
void spriteForm(const unsigned short *file, int form, int x, int y, int pattern, int isFlip);
void spriteSend(int chip, int address);

#endif	// __MAP_SPRITE_H__
