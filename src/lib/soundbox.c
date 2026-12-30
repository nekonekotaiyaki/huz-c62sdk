//--------------------------------------------------------------------------------------------------
// File		: soundbox.c
// Desc		: HuC6230（SOUND BOX）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/soundbox.h>
#include "io.h"

#define	WAVE_SIZE			(32)

//--------------------------------------------------------------------------------------------------
// soundbox_write_reg
// Desc		: レジスタに書く
// Param	: 番号（SOUNDBOX_*）
//			: 値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundbox_write_reg(int reg, unsigned char data)
{
	OUT8(0x100 + reg, data);
}
//--------------------------------------------------------------------------------------------------
// soundbox_write_psg_wave
// Desc		: 選んでいるチャンネルに、波形を書く。先頭から書けるように、チャンネルを止めて、書く位置を戻す
// Param	: 波形（5ビットを32個）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundbox_write_psg_wave(const unsigned char *wave)
{
	int i;

	soundbox_write_reg(SOUNDBOX_PSG_CONTROL, SOUNDBOX_PSG_DIRECT);
	soundbox_write_reg(SOUNDBOX_PSG_CONTROL, 0);
	for (i = 0; i < WAVE_SIZE; i++) {
		soundbox_write_reg(SOUNDBOX_PSG_WAVE, *wave++);
	}
}
