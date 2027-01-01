//--------------------------------------------------------------------------------------------------
// File		: plane.c
// Desc		: KING の BG の用意で、どのページでも同じところ
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>
#include "plane.h"

//--------------------------------------------------------------------------------------------------
// planeProgram
// Desc		: マイクロプログラムを送って、動かす
// Param	: 16個。前の8個がバンク0、後ろの8個がバンク1
// Return	: なし
//--------------------------------------------------------------------------------------------------
void planeProgram(const unsigned short *program)
{
	int i;

	king_write_reg(KING_BG_PROGRAM_CONTROL, 0);
	king_write_reg(KING_BG_PROGRAM_ADDRESS, 0);
	for (i = 0; i < PLANE_PROGRAM; i++) {
		king_write_reg(KING_BG_PROGRAM_DATA, program[i]);
	}
	king_write_reg(KING_BG_PROGRAM_CONTROL, KING_BG_PROGRAM_RUN);
}
//--------------------------------------------------------------------------------------------------
// planeProgramRotate
// Desc		: BG0 を、タイルの回転面にするマイクロプログラム。BAT はバンク0、CG はバンク1 に置くこと
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void planeProgramRotate(void)
{
	// 1ドットごとに、タイルの番号と絵を1回ずつ読む。バンクを2つとも使い切るので、ほかの面は出せない
	static const unsigned short program[PLANE_PROGRAM] = {
		KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE, KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE, KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE, KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE, KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE, KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE, KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE, KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE, KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE,
	};

	planeProgram(program);
}
