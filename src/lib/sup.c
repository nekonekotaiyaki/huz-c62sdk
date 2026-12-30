//--------------------------------------------------------------------------------------------------
// File		: sup.c
// Desc		: HuC6270（SUP）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/sup.h>
#include "io.h"

#define	SUP_AR(chip)		(0x400 + ((chip) << 8))		// 書くと番号、読むとステータス
#define	SUP_DR(chip)		(0x404 + ((chip) << 8))

//--------------------------------------------------------------------------------------------------
// sup_write_reg
// Desc		: レジスタに書く
// Param	: 0 か 1
//			: 番号（SUP_*）
//			: 値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void sup_write_reg(int chip, int reg, unsigned short data)
{
	OUT16(SUP_AR(chip), reg);
	OUT16(SUP_DR(chip), data);
}
//--------------------------------------------------------------------------------------------------
// sup_read_status
// Desc		: ステータスを読む。割り込みの印は、読むと消える
// Param	: 0 か 1
// Return	: SUP_STATUS_*
//--------------------------------------------------------------------------------------------------
unsigned short sup_read_status(int chip)
{
	return (IN16(SUP_AR(chip)));
}
//--------------------------------------------------------------------------------------------------
// sup_write_vram
// Desc		: VRAM に、続けて書く。進む幅は、SUP_CONTROL の SUP_STEP_*
// Param	: 0 か 1
//			: VRAM のアドレス（ワード）
//			: データ
//			: ワード数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void sup_write_vram(int chip, int address, const unsigned short *data, int words)
{
	int port;

	sup_write_reg(chip, SUP_WRITE_ADDRESS, address);
	OUT16(SUP_AR(chip), SUP_DATA);
	port = SUP_DR(chip);
	while (words > 0) {
		OUT16(port, *data++);
		words--;
	}
}
//--------------------------------------------------------------------------------------------------
// sup_fill_vram
// Desc		: VRAM を、同じ値で埋める
// Param	: 0 か 1
//			: VRAM のアドレス（ワード）
//			: 値
//			: ワード数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void sup_fill_vram(int chip, int address, unsigned short data, int words)
{
	int port;

	sup_write_reg(chip, SUP_WRITE_ADDRESS, address);
	OUT16(SUP_AR(chip), SUP_DATA);
	port = SUP_DR(chip);
	while (words > 0) {
		OUT16(port, data);
		words--;
	}
}
//--------------------------------------------------------------------------------------------------
// sup_read_vram
// Desc		: VRAM を、続けて読む
// Param	: 0 か 1
//			: VRAM のアドレス（ワード）
//			: 読んだデータの置き場所
//			: ワード数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void sup_read_vram(int chip, int address, unsigned short *data, int words)
{
	int port;

	sup_write_reg(chip, SUP_READ_ADDRESS, address);
	OUT16(SUP_AR(chip), SUP_DATA);
	port = SUP_DR(chip);
	while (words > 0) {
		*data++ = IN16(port);
		words--;
	}
}
