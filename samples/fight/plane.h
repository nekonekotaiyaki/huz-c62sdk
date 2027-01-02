//--------------------------------------------------------------------------------------------------
// File		: plane.h
// Desc		: KING の BG の用意で、どのページでも同じところ
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_PLANE_H__
#define	__FIGHT_PLANE_H__

// BAT と CG のレジスタは、1024 ワード単位。バンクは、マイクロプログラムの方で決まる
#define	PLANE_UNIT(address)	(((address) & 0x1FFFF) >> 10)
#define	PLANE_BANK1			(0x20000)			// バンク1 の先頭

// マイクロプログラム。8ドットを出す間に、2つのバンクから8回ずつ、何を読むか
#define	PLANE_PROGRAM		(16)
void planeProgram(const unsigned short *program);
void planeProgramRotate(void);			// BG0 を、タイルの回転面にする

#endif	// __FIGHT_PLANE_H__
