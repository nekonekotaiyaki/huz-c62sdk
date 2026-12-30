//--------------------------------------------------------------------------------------------------
// File		: king.c
// Desc		: HuC6272（KING）のレジスタと KRAM
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>
#include "io.h"
#include "king_io.h"

//--------------------------------------------------------------------------------------------------
// king_write_reg
// Desc		: レジスタに書く（16ビット）
// Param	: 番号（KING_*）
//			: 値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void king_write_reg(int reg, unsigned short data)
{
	OUT16(KING_AR, reg);
	OUT16(KING_DR, data);
}
//--------------------------------------------------------------------------------------------------
// king_write_reg32
// Desc		: レジスタに書く（32ビット。ヘッダーに [32] とあるもの）
// Param	: 番号（KING_*）
//			: 値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void king_write_reg32(int reg, unsigned long data)
{
	OUT16(KING_AR, reg);
	OUT32(KING_DR, data);
}
//--------------------------------------------------------------------------------------------------
// king_select_reg
// Desc		: レジスタの番号だけを書く。割り込みの終わりに、番号を元に戻すときに使う
// Param	: 番号（KING_*）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void king_select_reg(int reg)
{
	OUT16(KING_AR, reg);
}
//--------------------------------------------------------------------------------------------------
// king_read_reg
// Desc		: レジスタを読む（16ビット）
// Param	: 番号（KING_*）
// Return	: 値
//--------------------------------------------------------------------------------------------------
unsigned short king_read_reg(int reg)
{
	OUT16(KING_AR, reg);
	return (IN16(KING_DR));
}
//--------------------------------------------------------------------------------------------------
// king_read_reg32
// Desc		: レジスタを読む（32ビット）
// Param	: 番号（KING_*）
// Return	: 値
//--------------------------------------------------------------------------------------------------
unsigned long king_read_reg32(int reg)
{
	OUT16(KING_AR, reg);
	return (IN32(KING_DR));
}
//--------------------------------------------------------------------------------------------------
// king_read_status
// Desc		: ステータスを読む
// Param	: なし
// Return	: KING_STATUS_*
//--------------------------------------------------------------------------------------------------
unsigned long king_read_status(void)
{
	return (IN32(KING_STATUS));
}
//--------------------------------------------------------------------------------------------------
// king_write_kram
// Desc		: KRAM に、続けて書く
// Param	: KING_KRAM_ADDRESS で作ったアドレス
//			: データ
//			: ワード数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void king_write_kram(unsigned long address, const unsigned short *data, int words)
{
	king_write_reg32(KING_KRAM_WRITE_ADDRESS, address);
	OUT16(KING_AR, KING_KRAM_DATA);
	while (words > 0) {
		OUT16(KING_DR, *data++);
		words--;
	}
}
//--------------------------------------------------------------------------------------------------
// king_fill_kram
// Desc		: KRAM を、同じ値で埋める
// Param	: KING_KRAM_ADDRESS で作ったアドレス
//			: 値
//			: ワード数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void king_fill_kram(unsigned long address, unsigned short data, int words)
{
	king_write_reg32(KING_KRAM_WRITE_ADDRESS, address);
	OUT16(KING_AR, KING_KRAM_DATA);
	while (words > 0) {
		OUT16(KING_DR, data);
		words--;
	}
}
//--------------------------------------------------------------------------------------------------
// king_read_kram
// Desc		: KRAM を、続けて読む
// Param	: KING_KRAM_ADDRESS で作ったアドレス
//			: 読んだデータの置き場所
//			: ワード数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void king_read_kram(unsigned long address, unsigned short *data, int words)
{
	king_write_reg32(KING_KRAM_READ_ADDRESS, address);
	OUT16(KING_AR, KING_KRAM_DATA);
	while (words > 0) {
		*data++ = IN16(KING_DR);
		words--;
	}
}
