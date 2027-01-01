//--------------------------------------------------------------------------------------------------
// File		: cd.c
// Desc		: CD を読む
//			: SDK の king_scsi_* は、命令とデータを運ぶだけなので、ここで命令を組み立てる
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>
#include "cd.h"

#define	CD_ID				(2)			// CD-ROM ドライブの SCSI の番号

// 命令
#define	COMMAND_TEST		(0x00)		// 使えるか
#define	COMMAND_SENSE		(0x03)		// 失敗した理由
#define	COMMAND_READ		(0x28)
#define	COMMAND_TOC			(0x43)
#define	COMMAND_SIZE		(10)
#define	COMMAND_SIZE_SHORT	(6)

#define	SENSE_SIZE			(18)
#define	SENSE_KEY			(2)			// 理由の位置
#define	SENSE_NOT_READY		(0x02)

#define	TOC_HEAD			(4)
#define	TOC_ITEM			(8)
#define	TOC_TRACK_MAX		(99)
#define	TOC_SIZE			(TOC_HEAD + TOC_ITEM * (TOC_TRACK_MAX + 1))
#define	TOC_CONTROL_DATA	(0x04)		// データのトラック

#define	RETRY				(5)

static int sTop;						// データのトラックの先頭（ディスクの先頭から数えたセクター）

static int GetNumber(const unsigned char *p);
static void MakeRead(unsigned char *command, int sector, int count);
static int Command(const unsigned char *command, int commandSize, unsigned char *data, int size);

//--------------------------------------------------------------------------------------------------
// GetNumber
// Desc		: 上の桁から並んだ4バイトを、数にする
// Param	: データ
// Return	: 数
//--------------------------------------------------------------------------------------------------
static int GetNumber(const unsigned char *p)
{
	return ((p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]);
}
//--------------------------------------------------------------------------------------------------
// MakeRead
// Desc		: 読む命令を作る
// Param	: 作る先（COMMAND_SIZE バイト）
//			: セクターの番号
//			: セクターの数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeRead(unsigned char *command, int sector, int count)
{
	sector += sTop;
	command[0] = COMMAND_READ;
	command[1] = 0;
	command[2] = (unsigned char)(sector >> 24);
	command[3] = (unsigned char)(sector >> 16);
	command[4] = (unsigned char)(sector >> 8);
	command[5] = (unsigned char)sector;
	command[6] = 0;
	command[7] = (unsigned char)(count >> 8);
	command[8] = (unsigned char)count;
	command[9] = 0;
}
//--------------------------------------------------------------------------------------------------
// Command
// Desc		: 命令を1つ実行する。失敗したら、理由を聞いて、やり直す
//			: ディスクを入れ替えたあとの最初の命令は、そのことを知らせるために、1回失敗する決まり
// Param	: 命令
//			: 命令のバイト数
//			: データの置き場所
//			: データのバイト数
// Return	: CD_OK、CD_NO_DISC、CD_ERROR
//--------------------------------------------------------------------------------------------------
static int Command(const unsigned char *command, int commandSize, unsigned char *data, int size)
{
	static const unsigned char senseCommand[COMMAND_SIZE_SHORT] = { COMMAND_SENSE, 0, 0, 0, SENSE_SIZE, 0 };
	unsigned char sense[SENSE_SIZE];
	int done;
	int i;

	for (i = 0; i < RETRY; i++) {
		if (king_scsi_send_command(CD_ID, command, commandSize) != 0) {
			return (CD_ERROR);			// ドライブがない
		}
		done = (size > 0) ? king_scsi_read_data(data, size) : 0;
		if ((king_scsi_read_status() == 0) && (done >= 0)) {
			return (CD_OK);
		}
		sense[SENSE_KEY] = 0;
		if (king_scsi_send_command(CD_ID, senseCommand, COMMAND_SIZE_SHORT) == 0) {
			king_scsi_read_data(sense, SENSE_SIZE);
			king_scsi_read_status();
		}
		if ((sense[SENSE_KEY] & 0x0F) == SENSE_NOT_READY) {
			return (CD_NO_DISC);
		}
	}
	return (CD_ERROR);
}
//--------------------------------------------------------------------------------------------------
// cdInit
// Desc		: ディスクを調べて、データのトラックを探す
// Param	: なし
// Return	: CD_OK、CD_NO_DISC、CD_NO_DATA、CD_ERROR
//--------------------------------------------------------------------------------------------------
int cdInit(void)
{
	unsigned char command[COMMAND_SIZE];
	unsigned char toc[TOC_SIZE];
	const unsigned char *item;
	int result;
	int i;

	for (i = 0; i < COMMAND_SIZE; i++) {
		command[i] = 0;
	}
	command[0] = COMMAND_TEST;
	result = Command(command, COMMAND_SIZE_SHORT, 0, 0);
	if (result != CD_OK) {
		return (result);
	}

	command[0] = COMMAND_TOC;
	command[6] = 1;								// トラック1 から
	command[7] = (unsigned char)(TOC_SIZE >> 8);
	command[8] = (unsigned char)TOC_SIZE;
	result = Command(command, COMMAND_SIZE, toc, TOC_SIZE);
	if (result != CD_OK) {
		return (result);
	}
	for (i = toc[2]; i <= toc[3]; i++) {		// 最初と最後のトラックの番号
		item = &toc[TOC_HEAD + (i - toc[2]) * TOC_ITEM];
		if ((item[1] & TOC_CONTROL_DATA) != 0) {
			sTop = GetNumber(&item[4]);
			return (CD_OK);
		}
	}
	return (CD_NO_DATA);
}
//--------------------------------------------------------------------------------------------------
// cdRead
// Desc		: メインメモリに読む。終わるまで戻らない
// Param	: セクターの番号
//			: 置き場所
//			: セクターの数
// Return	: CD_OK、CD_NO_DISC、CD_ERROR
//--------------------------------------------------------------------------------------------------
int cdRead(int sector, void *data, int count)
{
	unsigned char command[COMMAND_SIZE];

	MakeRead(command, sector, count);
	return (Command(command, COMMAND_SIZE, (unsigned char *)data, count * CD_SECTOR_SIZE));
}
//--------------------------------------------------------------------------------------------------
// cdStartKram
// Desc		: KRAM に読み始める。すぐ戻る。終わるまで、cdPoll 以外を呼ばないこと
// Param	: セクターの番号
//			: KRAM のアドレス（ワード）。ページは、先に決めておく
//			: セクターの数
// Return	: CD_OK、CD_ERROR
//--------------------------------------------------------------------------------------------------
int cdStartKram(int sector, unsigned int address, int count)
{
	unsigned char command[COMMAND_SIZE];

	MakeRead(command, sector, count);
	if (king_scsi_send_command(CD_ID, command, COMMAND_SIZE) != 0) {
		return (CD_ERROR);
	}
	king_scsi_start_dma(address, count * CD_SECTOR_SIZE);
	return (CD_OK);
}
//--------------------------------------------------------------------------------------------------
// cdPoll
// Desc		: KRAM に読み終わったか調べる。待たない
// Param	: なし
// Return	: CD_BUSY=まだ、CD_OK=終わった、CD_ERROR=失敗した
//--------------------------------------------------------------------------------------------------
int cdPoll(void)
{
	int result;

	result = king_scsi_check_dma();
	if (result == KING_SCSI_DMA_BUSY) {
		return (CD_BUSY);
	}
	return (((king_scsi_read_status() == 0) && (result == KING_SCSI_DMA_DONE)) ? CD_OK : CD_ERROR);
}
