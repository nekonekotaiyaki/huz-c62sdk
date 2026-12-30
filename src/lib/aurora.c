//--------------------------------------------------------------------------------------------------
// File		: aurora.c
// Desc		: HuC6273（AURORA）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/aurora.h>
#include "io.h"

#define	AURORA_REG(reg)			(0x500000 + (reg))
#define	AURORA_PACKED			(0x510000)
#define	AURORA_UNPACKED			(0x520000)
#define	FIFO_FREE_MASK			(0xFF)		// AURORA_FIFO を読んだとき（AURORA_FIFO_STATUS）の、空いているワード数

static void WriteWords(int address, const unsigned short *data, int words);

//--------------------------------------------------------------------------------------------------
// WriteWords
// Desc		: アドレスを進めながら、続けて書く
// Param	: 書く番地
//			: データ
//			: ワード数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void WriteWords(int address, const unsigned short *data, int words)
{
	while (words > 0) {
		OUT16(address, *data++);
		address += 2;
		words--;
	}
}
//--------------------------------------------------------------------------------------------------
// aurora_write_reg
// Desc		: レジスタに書く
// Param	: 番号（AURORA_*）
//			: 値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void aurora_write_reg(int reg, unsigned short data)
{
	OUT16(AURORA_REG(reg), data);
}
//--------------------------------------------------------------------------------------------------
// aurora_read_reg
// Desc		: レジスタを読む
// Param	: 番号（AURORA_*）
// Return	: 値
//--------------------------------------------------------------------------------------------------
unsigned short aurora_read_reg(int reg)
{
	return (IN16(AURORA_REG(reg)));
}
//--------------------------------------------------------------------------------------------------
// aurora_send_command
// Desc		: コマンドの列を送る。空きを待ちながら、順に書くだけ。中身は見ない
// Param	: コマンドの列
//			: ワード数
// Return	: なし
// CAUTION	: 空きができるまで戻らない。HuC6273 が止まっていると、戻らない
//--------------------------------------------------------------------------------------------------
void aurora_send_command(const unsigned short *command, int words)
{
	int fifo;
	int free;

	fifo = AURORA_REG(AURORA_FIFO);
	while (words > 0) {
		free = IN16(fifo) & FIFO_FREE_MASK;
		if (free > words) {
			free = words;
		}
		words -= free;
		while (free > 0) {
			OUT16(fifo, *command++);
			free--;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// aurora_run_command
// Desc		: テクスチャのメモリに置いたコマンドの列（マクロ）を動かす。終わるのは待たない
// Param	: バンク
//			: バンクの中のアドレス（packed）
//			: ワード数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void aurora_run_command(int bank, int address, int words)
{
	OUT16(AURORA_REG(AURORA_MACRO_BANK), bank);
	OUT16(AURORA_REG(AURORA_MACRO_ADDRESS), address);
	OUT16(AURORA_REG(AURORA_MACRO_COUNT), words * 2);
}
//--------------------------------------------------------------------------------------------------
// aurora_end_command
// Desc		: 組み立てたコマンドの、先頭の語に長さを入れる
// Param	: 先頭の語（AURORA_CMD_* だけを書いておく）
//			: 最後の語の次
// Return	: なし
//--------------------------------------------------------------------------------------------------
void aurora_end_command(unsigned short *head, const unsigned short *p)
{
	*head |= p - head;
}
//--------------------------------------------------------------------------------------------------
// aurora_write_texture_packed
// Desc		: テクスチャのメモリに書く（1語で2テクセル。下位8ビットずつ）
// Param	: バンク
//			: バンクの中のアドレス（0〜0xFFFE）
//			: データ
//			: ワード数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void aurora_write_texture_packed(int bank, int address, const unsigned short *data, int words)
{
	OUT16(AURORA_REG(AURORA_MACRO_BANK), bank);
	WriteWords(AURORA_PACKED + address, data, words);
}
//--------------------------------------------------------------------------------------------------
// aurora_write_texture_unpacked
// Desc		: テクスチャのメモリに書く（1語で1テクセル。9ビット）
// Param	: バンク
//			: バンクの中のアドレス（0〜0x1FFFE）
//			: データ
//			: ワード数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void aurora_write_texture_unpacked(int bank, int address, const unsigned short *data, int words)
{
	OUT16(AURORA_REG(AURORA_MACRO_BANK), bank);
	WriteWords(AURORA_UNPACKED + address, data, words);
}
