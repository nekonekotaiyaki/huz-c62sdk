//--------------------------------------------------------------------------------------------------
// File		: king_scsi_dma.c
// Desc		: HuC6272（KING）の SCSI。データを、DMA で KRAM へ入れる
//			: 割り込みは使わない。終わったかどうかは、レジスタを読んで調べる
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>

// KING_SCSI_MODE
#define	MODE_DMA			(0x02)

// KING_SCSI_BUS
#define	BUS_REQ				(0x20)
#define	BUS_PHASE(value)	(((value) >> 2) & 7)	// KING_SCSI_TARGET と同じ並び

#define	PHASE_DATA_IN		(1)

//--------------------------------------------------------------------------------------------------
// king_scsi_start_dma
// Desc		: データの受け取りを始める。命令を送ったあとに呼ぶ。データが来るのを待たずに戻る
// Param	: KRAM のアドレス（ワード）
//			: バイト数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void king_scsi_start_dma(unsigned int address, int size)
{
	king_write_reg(KING_SCSI_TARGET, PHASE_DATA_IN);
	king_write_reg32(KING_SCSI_DMA_ADDRESS, address);
	king_write_reg32(KING_SCSI_DMA_COUNT, size);
	king_write_reg(KING_SCSI_DMA_CONTROL, KING_SCSI_DMA_ENABLE);
	king_write_reg(KING_SCSI_MODE, MODE_DMA);
	king_write_reg(KING_SCSI_DMA_RECEIVE, 0);
}
//--------------------------------------------------------------------------------------------------
// king_scsi_check_dma
// Desc		: 受け取りが終わったか調べる。終わっていたら、後始末をする。待たない
// Param	: なし
// Return	: KING_SCSI_DMA_BUSY=まだ、KING_SCSI_DMA_DONE=全部来た、KING_SCSI_ERROR=途中で終わった
//--------------------------------------------------------------------------------------------------
int king_scsi_check_dma(void)
{
	int value;
	int result;

	// バスを先に見る。相手が送り終わって、次の段階に進んでいるのに、終わりの印がなければ、途中で終わっている
	value = king_read_reg(KING_SCSI_BUS);
	result = KING_SCSI_DMA_DONE;
	if ((king_read_reg(KING_SCSI_DMA_CONTROL) & KING_SCSI_DMA_END) == 0) {		// 読むと消える
		if (((value & BUS_REQ) == 0) || (BUS_PHASE(value) == PHASE_DATA_IN)) {
			return (KING_SCSI_DMA_BUSY);
		}
		king_write_reg(KING_SCSI_DMA_CONTROL, 0);
		result = KING_SCSI_ERROR;
	}
	king_write_reg(KING_SCSI_MODE, 0);
	return (result);
}
