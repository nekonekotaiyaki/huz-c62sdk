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
