//--------------------------------------------------------------------------------------------------
// File		: cd.c
// Desc		: CD を、メインメモリに読む
//			: SDK の king_scsi_* は、命令とデータを運ぶだけなので、ここで命令を組み立てる
//			:
//			: 少しずつ読むときの考え方:
//			: - 倍速の CD が1秒に読むのは 150 セクター。1フレーム（1/60 秒）には、2、3セクターしか届かない
//			: - 読む場所まで、頭が動く間は、0.3 秒くらい何も届かない
//			: - だから、終わるまで待つと、ほとんどの時間を、何もしないで過ごすことになる。届いた分だけ受け取って、すぐ戻る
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

#define	UPDATE_SECTORS		(3)			// 1回の cdUpdate で受け取る上限。多いと、ほかの処理の時間がなくなる

static int sTop;						// データのトラックの先頭（ディスクの先頭から数えたセクター）

// 少しずつ読んでいるもの
static int sSector;
static unsigned char *sData;
static int sCount;						// 全部のセクターの数
static int sDone;						// 読めたセクターの数
static int sIsSent;						// 命令を送ってある
static int sFailed;						// 続けて失敗した回数

static int GetNumber(const unsigned char *p);
static void MakeRead(unsigned char *command, int sector, int count);
static int Sense(void);
static int Command(const unsigned char *command, int commandSize, unsigned char *data, int size);
static int Fail(void);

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
// Sense
// Desc		: 失敗した理由を聞く
// Param	: なし
// Return	: CD_NO_DISC=ディスクがない、CD_ERROR=ほかの理由
//--------------------------------------------------------------------------------------------------
static int Sense(void)
{
	static const unsigned char command[COMMAND_SIZE_SHORT] = { COMMAND_SENSE, 0, 0, 0, SENSE_SIZE, 0 };
	unsigned char sense[SENSE_SIZE];

	sense[SENSE_KEY] = 0;
	if (king_scsi_send_command(CD_ID, command, COMMAND_SIZE_SHORT) == 0) {
		king_scsi_read_data(sense, SENSE_SIZE);
		king_scsi_read_status();
	}
	return (((sense[SENSE_KEY] & 0x0F) == SENSE_NOT_READY) ? CD_NO_DISC : CD_ERROR);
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
		if (Sense() == CD_NO_DISC) {
			return (CD_NO_DISC);
		}
	}
	return (CD_ERROR);
}
//--------------------------------------------------------------------------------------------------
// Fail
// Desc		: 少しずつ読んでいる途中で、失敗したとき。理由を聞いて、次の cdUpdate で、残りを頼み直す
// Param	: なし
// Return	: CD_BUSY=やり直す、CD_NO_DISC、CD_ERROR=何度やってもだめ
//--------------------------------------------------------------------------------------------------
static int Fail(void)
{
	int result;

	sIsSent = 0;
	sFailed++;
	result = Sense();
	return (((result == CD_NO_DISC) || (sFailed >= RETRY)) ? result : CD_BUSY);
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
// cdStart
// Desc		: 少しずつ読み始める。頼むのは、最初の cdUpdate。終わるまで、ほかの cd* を呼ばないこと
// Param	: セクターの番号
//			: 置き場所
//			: セクターの数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void cdStart(int sector, void *data, int count)
{
	sSector = sector;
	sData = (unsigned char *)data;
	sCount = count;
	sDone = 0;
	sIsSent = 0;
	sFailed = 0;
}
//--------------------------------------------------------------------------------------------------
// cdUpdate
// Desc		: 届いている分だけ受け取る。届いていなければ、待たずに戻る
// Param	: なし
// Return	: CD_BUSY=まだ、CD_OK=全部読めた、CD_NO_DISC、CD_ERROR
//--------------------------------------------------------------------------------------------------
int cdUpdate(void)
{
	unsigned char command[COMMAND_SIZE];
	int i;

	if (!sIsSent) {
		MakeRead(command, sSector + sDone, sCount - sDone);
		if (king_scsi_send_command(CD_ID, command, COMMAND_SIZE) != 0) {
			return (CD_ERROR);
		}
		sIsSent = 1;
	}

	for (i = 0; (i < UPDATE_SECTORS) && king_scsi_is_ready(); i++) {
		if (sDone < sCount) {
			if (king_scsi_read_data(sData + sDone * CD_SECTOR_SIZE, CD_SECTOR_SIZE) != CD_SECTOR_SIZE) {
				king_scsi_read_status();
				return (Fail());				// データの代わりに、失敗の知らせが来た
			}
			sDone++;
			sFailed = 0;
		}
		else {
			return ((king_scsi_read_status() == 0) ? CD_OK : Fail());
		}
	}
	return (CD_BUSY);
}
//--------------------------------------------------------------------------------------------------
// cdGetCount
// Desc		: 読めたセクターの数。進み具合を出すときに使う
// Param	: なし
// Return	: セクターの数
//--------------------------------------------------------------------------------------------------
int cdGetCount(void)
{
	return (sDone);
}
