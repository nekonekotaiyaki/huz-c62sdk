//--------------------------------------------------------------------------------------------------
// File		: king_scsi.c
// Desc		: HuC6272（KING）の SCSI。CPU で、1バイトずつ受け渡す
//			: 割り込みは使わない。データの受け取りは、読むだけで ACK が返る擬似 DMA を使う
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>
#include "king_io.h"

// KING_SCSI_INITIATOR
#define	INITIATOR_RST		(0x80)
#define	INITIATOR_ACK		(0x10)
#define	INITIATOR_SEL		(0x04)
#define	INITIATOR_DATA		(0x01)		// データバスに出力する

// KING_SCSI_MODE
#define	MODE_DMA			(0x02)

// KING_SCSI_BUS
#define	BUS_BSY				(0x40)
#define	BUS_REQ				(0x20)
#define	BUS_PHASE(value)	(((value) >> 2) & 7)	// KING_SCSI_TARGET と同じ並び

// KING_SCSI_BUS_STATUS。上位16ビットは、擬似 DMA のデータ
#define	STATUS_DMA_REQUEST	(0x40)
#define	STATUS_PHASE_MATCH	(0x08)

// フェーズ
#define	PHASE_DATA_OUT		(0)
#define	PHASE_DATA_IN		(1)
#define	PHASE_COMMAND		(2)
#define	PHASE_STATUS		(3)
#define	PHASE_IN			(1)			// 相手から受け取る向きのビット
#define	PHASE_FREE			(-1)		// バスが空いた
#define	PHASE_TIMEOUT		(-2)

// 待つ回数。止まらないための上限
// CAUTION: 1回あたりの時間は、I/O のウェイトによる。選択は数ミリ秒、返事は数秒より長いつもりの値
#define	WAIT_SELECT			(5000)
#define	WAIT_REQ			(4000000)
#define	WAIT_FREE			(200000)
#define	WAIT_RESET			(1000)

static int WaitBus(int mask, int value, int count);
static int WaitPhase(void);
static int Transfer(int phase, int data);
static int Abort(void);

//--------------------------------------------------------------------------------------------------
// WaitBus
// Desc		: バスの信号が、決まった値になるまで待つ
// Param	: 見る信号（BUS_*）
//			: 待つ値
//			: 待つ回数の上限
// Return	: 0=なった、KING_SCSI_ERROR=ならなかった
//--------------------------------------------------------------------------------------------------
static int WaitBus(int mask, int value, int count)
{
	OUT16(KING_AR, KING_SCSI_BUS);
	while (count > 0) {
		if ((IN16(KING_DR) & mask) == value) {
			return (0);
		}
		count--;
	}
	return (KING_SCSI_ERROR);
}
//--------------------------------------------------------------------------------------------------
// WaitPhase
// Desc		: 相手が次のバイトを求めるまで待って、フェーズを合わせる
// Param	: なし
// Return	: フェーズ、PHASE_FREE、PHASE_TIMEOUT
//--------------------------------------------------------------------------------------------------
static int WaitPhase(void)
{
	int count;
	int value;

	OUT16(KING_AR, KING_SCSI_BUS);
	for (count = WAIT_REQ; count > 0; count--) {
		value = IN16(KING_DR);
		if ((value & BUS_BSY) == 0) {
			return (PHASE_FREE);
		}
		if ((value & BUS_REQ) != 0) {
			value = BUS_PHASE(value);
			king_write_reg(KING_SCSI_TARGET, value);
			return (value);
		}
	}
	return (PHASE_TIMEOUT);
}
//--------------------------------------------------------------------------------------------------
// Transfer
// Desc		: 1バイトを受け渡す。フェーズは、先に合わせておくこと
// Param	: フェーズ
//			: 送るデータ。受け取るときは、見ない
// Return	: 受け取ったデータ（送ったときは 0）、KING_SCSI_ERROR=返事がない
//--------------------------------------------------------------------------------------------------
static int Transfer(int phase, int data)
{
	int initiator;
	int result;

	initiator = 0;
	if ((phase & PHASE_IN) != 0) {
		data = king_read_reg(KING_SCSI_DATA) & 0xFF;
	}
	else {
		initiator = INITIATOR_DATA;
		king_write_reg(KING_SCSI_DATA, data);
		king_write_reg(KING_SCSI_INITIATOR, initiator);
		data = 0;
	}
	king_write_reg(KING_SCSI_INITIATOR, initiator | INITIATOR_ACK);
	result = WaitBus(BUS_REQ, 0, WAIT_REQ);
	king_write_reg(KING_SCSI_INITIATOR, 0);
	return ((result == 0) ? data : result);
}
//--------------------------------------------------------------------------------------------------
// Abort
// Desc		: バスをリセットして、空ける
// Param	: なし
// Return	: いつも KING_SCSI_ERROR
//--------------------------------------------------------------------------------------------------
static int Abort(void)
{
	int i;

	king_write_reg(KING_SCSI_MODE, 0);
	// CAUTION: リセットの長さは、SCSI の決まり（25マイクロ秒以上）より十分長いつもりの値
	king_write_reg(KING_SCSI_INITIATOR, INITIATOR_RST);
	for (i = 0; i < WAIT_RESET; i++) {
		(void)king_read_reg(KING_SCSI_INITIATOR);
	}
	king_write_reg(KING_SCSI_INITIATOR, 0);
	WaitBus(BUS_BSY, 0, WAIT_FREE);
	return (KING_SCSI_ERROR);
}
//--------------------------------------------------------------------------------------------------
// king_scsi_send_command
// Desc		: 相手を選んで、命令を送る
// Param	: 相手の ID
//			: 命令
//			: 命令のバイト数
// Return	: 0=送った、KING_SCSI_ERROR=相手がいない、返事がない
//--------------------------------------------------------------------------------------------------
int king_scsi_send_command(int id, const unsigned char *cdb, int size)
{
	int phase;

	king_write_reg(KING_SCSI_MODE, 0);
	king_write_reg(KING_SCSI_INITIATOR, 0);
	if (WaitBus(BUS_BSY, 0, WAIT_FREE) != 0) {
		Abort();
	}

	king_write_reg(KING_SCSI_DATA, 1 << id);
	king_write_reg(KING_SCSI_INITIATOR, INITIATOR_DATA | INITIATOR_SEL);
	phase = WaitBus(BUS_BSY, BUS_BSY, WAIT_SELECT);
	king_write_reg(KING_SCSI_INITIATOR, 0);
	if (phase != 0) {
		return (KING_SCSI_ERROR);
	}

	while (size > 0) {
		phase = WaitPhase();
		if (phase != PHASE_COMMAND) {
			// 相手が途中で断ったとき。理由は、king_scsi_read_status で分かる
			return ((phase == PHASE_STATUS) ? 0 : Abort());
		}
		if (Transfer(phase, *cdb++) < 0) {
			return (Abort());
		}
		size--;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// king_scsi_read_data
// Desc		: データを受け取る。何回かに分けて呼んでもよい
// Param	: データの置き場所
//			: 受け取るバイト数の上限
// Return	: 受け取ったバイト数。相手が送り終わったら、少なくなる（0 もある）
//			: KING_SCSI_ERROR=返事がない
//--------------------------------------------------------------------------------------------------
int king_scsi_read_data(unsigned char *data, int size)
{
	unsigned char *p;
	unsigned int value;
	int wait;
	int phase;

	p = data;
	while (size > 0) {
		phase = WaitPhase();
		if (phase != PHASE_DATA_IN) {
			if ((phase == PHASE_TIMEOUT) || (phase == PHASE_FREE)) {
				return (Abort());
			}
			break;
		}

		king_write_reg(KING_SCSI_MODE, MODE_DMA);
		king_write_reg(KING_SCSI_DMA_RECEIVE, 0);
		OUT16(KING_AR, KING_SCSI_BUS_STATUS);
		wait = WAIT_REQ;
		while (size > 0) {
			value = IN32(KING_DR);
			if ((value & STATUS_DMA_REQUEST) != 0) {
				*p++ = (unsigned char)(value >> 16);
				size--;
				wait = WAIT_REQ;
			}
			else {
				wait--;
				if (wait == 0) {
					return (Abort());
				}
				if ((value & STATUS_PHASE_MATCH) == 0) {
					break;
				}
			}
		}
		king_write_reg(KING_SCSI_MODE, 0);
	}
	return (p - data);
}
//--------------------------------------------------------------------------------------------------
// king_scsi_read_status
// Desc		: 終わりまで進めて、状態を受け取る。読まずに残っているデータは、捨てる
// Param	: なし
// Return	: 状態（0 なら、うまくいった）、KING_SCSI_ERROR=返事がない
//--------------------------------------------------------------------------------------------------
int king_scsi_read_status(void)
{
	int status;
	int phase;
	int value;

	status = KING_SCSI_ERROR;
	for (;;) {
		phase = WaitPhase();
		if (phase == PHASE_FREE) {
			return (status);
		}
		if (phase == PHASE_TIMEOUT) {
			return (Abort());
		}
		value = Transfer(phase, 0);
		if (value < 0) {
			return (Abort());
		}
		if (phase == PHASE_STATUS) {
			status = value;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// king_scsi_is_ready
// Desc		: 相手が、次のバイトを用意できているか調べる。待たない
// Param	: なし
// Return	: 用意できていれば 0 以外
//--------------------------------------------------------------------------------------------------
int king_scsi_is_ready(void)
{
	return (king_read_reg(KING_SCSI_BUS) & BUS_REQ);
}
