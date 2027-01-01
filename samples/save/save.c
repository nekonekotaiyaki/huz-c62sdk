//--------------------------------------------------------------------------------------------------
// File		: save.c
// Desc		: セーブデータの読み書き
//			: 
//			: 置き場所は /SRAM/HUZSAVE.FSW/SLOT1.DAT など。ルートには、自分のディレクトリを1つだけ作る約束（fsys.h の冒頭）
//			: 
//			: 書いている途中で電源が切れても、前のデータが残るように、次の順番で書く
//			:   1. 別の名前（SLOT1.NEW）で、最後まで書く
//			:   2. 読み直して、正しく書けたか確かめる
//			:   3. 前のデータ（SLOT1.DAT）を消す
//			:   4. SLOT1.NEW の名前を、SLOT1.DAT に変える
//			: 途中で切れると SLOT1.NEW が残る。次に読むときに、最後まで書けていれば3からの続きをして、途中なら捨てる（Recover）
//			: 
//			: データの前に、ゲームの印、大きさ、チェックサムを付けて、壊れていたら分かるようにする
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/fsys.h>
#include <huz/irq.h>
#include "save.h"

#define	SAVE_DIR			"HUZSAVE.FSW"	// ゲームのディレクトリ。「18文字まで.メーカー ID」。フリーソフトの ID は FSW
#define	SAVE_ID				(0x31565348)	// ファイルの先頭の印。データの中身を変えたら、これも変える
#define	SAVE_DATE			(FSYS_TIME(2027, 1, 1, 0, 0, 0))	// ファイルの日時。時計がないので、発売日などを入れる

// ファイルの種類
#define	FILE_DATA			(0)
#define	FILE_NEW			(1)				// 書いている途中のもの

#define	NAME_SIZE			(16)
#define	HEAP_SIZE			(4096)			// ROM のファイルシステムが使うメモリ

// ファイルの先頭
typedef struct _SAVEHEAD {
	int				id;
	int				size;
	unsigned int	sum;
} SAVEHEAD;

typedef struct _SAVEFILE {
	SAVEHEAD		head;
	unsigned char	data[SAVE_DATA_MAX];
} SAVEFILE;

static const char *const sDrive[SAVE_DRIVE_COUNT] = { "/SRAM", "/CARD" };
static const char *const sFile[] = { ".DAT", ".NEW" };

static unsigned char sHeap[HEAP_SIZE];
static SAVEFILE sWork;						// 読み書きの途中で使う

static char *AddText(char *p, const char *text);
static void MakeName(char *name, int slot, int kind);
static void MakePath(char *path, int drive, int slot, int kind);
static int ToResult(int error);
static void CopyBytes(unsigned char *to, const unsigned char *from, int size);
static unsigned int Sum(const unsigned char *data, int size);
static int ReadFile(const char *path, SAVEFILE *file, int size);
static int WriteFile(const char *path, const SAVEFILE *file, int size);
static int Replace(int drive, int slot);
static void Recover(int drive, int slot, int size);
static int Need(int drive, int size);
static int Write(int drive, int slot, const void *data, int size);

//--------------------------------------------------------------------------------------------------
// AddText
// Desc		: 文字列を足す
// Param	: 足すところ
//			: 文字列
// Return	: 終わりの 0 のところ
//--------------------------------------------------------------------------------------------------
static char *AddText(char *p, const char *text)
{
	while (*text != 0) {
		*p++ = *text++;
	}
	*p = 0;
	return (p);
}
//--------------------------------------------------------------------------------------------------
// MakeName
// Desc		: ファイルの名前を作る（SLOT1.DAT など）
// Param	: 作る先（NAME_SIZE バイト）
//			: スロットの番号
//			: FILE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeName(char *name, int slot, int kind)
{
	char number[2];

	number[0] = (char)('1' + slot);
	number[1] = 0;
	name = AddText(name, "SLOT");
	name = AddText(name, number);
	AddText(name, sFile[kind]);
}
//--------------------------------------------------------------------------------------------------
// MakePath
// Desc		: ファイルのパスを作る
// Param	: 作る先（FSYS_PATH_MAX バイト）
//			: SAVE_SRAM か SAVE_CARD
//			: スロットの番号
//			: FILE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakePath(char *path, int drive, int slot, int kind)
{
	path = AddText(path, sDrive[drive]);
	path = AddText(path, "/" SAVE_DIR "/");
	MakeName(path, slot, kind);
}
//--------------------------------------------------------------------------------------------------
// ToResult
// Desc		: ファイルシステムのエラーを、SAVE_* にする
// Param	: fsys_* の戻り値
// Return	: SAVE_*
//--------------------------------------------------------------------------------------------------
static int ToResult(int error)
{
	if (error >= 0) {
		return (SAVE_OK);
	}
	switch (error) {
	case NO_FILES:
	case BAD_PATH:					// ディレクトリが、まだない
		return (SAVE_EMPTY);
	case DISK_FULL:
	case DIR_FULL:
		return (SAVE_FULL);
	case NOT_RDY:
		return (SAVE_NO_CARD);
	case NOT_FMT:
		return (SAVE_NOT_FORMATTED);
	case BAD_FAT:
		return (SAVE_BROKEN);
	}
	return (SAVE_ERROR);
}
//--------------------------------------------------------------------------------------------------
// CopyBytes
// Desc		: 写す
// Param	: 写す先
//			: 元
//			: バイト数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void CopyBytes(unsigned char *to, const unsigned char *from, int size)
{
	while (size-- > 0) {
		*to++ = *from++;
	}
}
//--------------------------------------------------------------------------------------------------
// Sum
// Desc		: チェックサム。順番が入れ替わっても分かるように、回しながら足す
// Param	: データ
//			: バイト数
// Return	: チェックサム
//--------------------------------------------------------------------------------------------------
static unsigned int Sum(const unsigned char *data, int size)
{
	unsigned int sum;

	sum = SAVE_ID;
	while (size-- > 0) {
		sum = ((sum << 5) | (sum >> 27)) + *data++;
	}
	return (sum);
}
//--------------------------------------------------------------------------------------------------
// ReadFile
// Desc		: ファイルを1つ読んで、正しいか調べる
// Param	: パス
//			: 読む先
//			: データのバイト数
// Return	: SAVE_*
//--------------------------------------------------------------------------------------------------
static int ReadFile(const char *path, SAVEFILE *file, int size)
{
	int handle;
	int done;

	handle = fsys_open((const unsigned char *)path, O_READ);
	if (handle < 0) {
		return (ToResult(handle));
	}
	done = fsys_read(handle, (unsigned char *)file, (int)sizeof(SAVEHEAD) + size);
	fsys_close(handle);
	if (done < 0) {
		return (ToResult(done));
	}
	if ((done != (int)sizeof(SAVEHEAD) + size) || (file->head.id != SAVE_ID) || (file->head.size != size) || (file->head.sum != Sum(file->data, size))) {
		return (SAVE_BROKEN);
	}
	return (SAVE_OK);
}
//--------------------------------------------------------------------------------------------------
// WriteFile
// Desc		: ファイルを1つ書く
// Param	: パス
//			: 書くもの
//			: データのバイト数
// Return	: SAVE_*
//--------------------------------------------------------------------------------------------------
static int WriteFile(const char *path, const SAVEFILE *file, int size)
{
	int handle;
	int done;
	int closed;

	handle = fsys_open((const unsigned char *)path, O_WRITE | O_CREAT | O_TRUNC);
	if (handle < 0) {
		return (ToResult(handle));
	}
	done = fsys_write(handle, (const unsigned char *)file, (int)sizeof(SAVEHEAD) + size);
	closed = fsys_close(handle);		// 大きさは、ここで書かれる。忘れると、中身が失われる
	if (done < 0) {
		return (ToResult(done));
	}
	if (done != (int)sizeof(SAVEHEAD) + size) {
		return (SAVE_FULL);
	}
	return (ToResult(closed));
}
//--------------------------------------------------------------------------------------------------
// Replace
// Desc		: 書き終わった SLOTn.NEW を、SLOTn.DAT と入れ替える
// Param	: SAVE_SRAM か SAVE_CARD
//			: スロットの番号
// Return	: SAVE_*
//--------------------------------------------------------------------------------------------------
static int Replace(int drive, int slot)
{
	char path[FSYS_PATH_MAX];
	char name[NAME_SIZE];
	int result;

	MakePath(path, drive, slot, FILE_DATA);
	result = ToResult(fsys_delete((const unsigned char *)path));
	if ((result != SAVE_OK) && (result != SAVE_EMPTY)) {
		return (result);
	}
	MakePath(path, drive, slot, FILE_NEW);
	MakeName(name, slot, FILE_DATA);
	return (ToResult(fsys_rename((const unsigned char *)path, (const unsigned char *)name)));
}
//--------------------------------------------------------------------------------------------------
// Recover
// Desc		: 書いている途中で電源が切れたあとの始末。SLOTn.NEW が、正しく書けていれば入れ替えて、途中なら捨てる
// Param	: SAVE_SRAM か SAVE_CARD
//			: スロットの番号
//			: データのバイト数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Recover(int drive, int slot, int size)
{
	char path[FSYS_PATH_MAX];
	int result;

	MakePath(path, drive, slot, FILE_NEW);
	result = ReadFile(path, &sWork, size);
	if (result == SAVE_OK) {
		Replace(drive, slot);
	}
	else if (result == SAVE_BROKEN) {
		fsys_delete((const unsigned char *)path);
	}
}
//--------------------------------------------------------------------------------------------------
// Need
// Desc		: 書くのに要る空きを調べる。ファイルは、ブロックの単位で場所を取る
//			: ディレクトリが増える分を見て、1ブロック余分に要ることにする
// Param	: SAVE_SRAM か SAVE_CARD
//			: データのバイト数
// Return	: バイト数。負の数なら、fsys_* のエラー
//--------------------------------------------------------------------------------------------------
static int Need(int drive, int size)
{
	int block;

	block = fsys_getblocks((const unsigned char *)sDrive[drive]);
	if (block <= 0) {
		return (block);
	}
	size += (int)sizeof(SAVEHEAD);
	return ((size + block - 1) / block * block + block);
}
//--------------------------------------------------------------------------------------------------
// Write
// Desc		: 書く。手順は、冒頭の説明の通り
// Param	: SAVE_SRAM か SAVE_CARD
//			: スロットの番号
//			: データ
//			: データのバイト数
// Return	: SAVE_*
//--------------------------------------------------------------------------------------------------
static int Write(int drive, int slot, const void *data, int size)
{
	char path[FSYS_PATH_MAX];
	int need;
	int space;
	int result;

	Recover(drive, slot, size);

	need = Need(drive, size);
	if (need < 0) {
		return (ToResult(need));
	}
	space = fsys_diskfree((const unsigned char *)sDrive[drive]);
	if (space < need) {
		return ((space < 0) ? ToResult(space) : SAVE_FULL);
	}

	AddText(AddText(path, sDrive[drive]), "/" SAVE_DIR);
	result = fsys_mkdir((const unsigned char *)path);
	if ((result < 0) && (result != FILE_EXIST)) {
		return (ToResult(result));
	}

	sWork.head.id = SAVE_ID;
	sWork.head.size = size;
	sWork.head.sum = Sum((const unsigned char *)data, size);
	CopyBytes(sWork.data, (const unsigned char *)data, size);
	MakePath(path, drive, slot, FILE_NEW);
	result = WriteFile(path, &sWork, size);
	if (result == SAVE_OK) {
		result = ReadFile(path, &sWork, size);
	}
	if (result != SAVE_OK) {
		fsys_delete((const unsigned char *)path);
		return ((result == SAVE_EMPTY) ? SAVE_ERROR : result);
	}
	return (Replace(drive, slot));
}

// ここから下が、ほかから呼ぶもの
// fsys_* の間は、割り込みを止める。割り込みのハンドラで static の変数を使っていると、fsys_* の途中では、正しく読み書きできない
// （fsys_* は、変数を指すレジスタ gp を、一時的に差し替えて動くため）

//--------------------------------------------------------------------------------------------------
// saveInit
// Desc		: 使えるようにする。1回だけ呼ぶ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void saveInit(void)
{
	unsigned int psw;

	psw = irq_disable();
	fsys_init(sHeap, sHeap + HEAP_SIZE, 0);
	fsys_datetime(SAVE_DATE);
	irq_restore(psw);
}
//--------------------------------------------------------------------------------------------------
// saveCheck
// Desc		: 場所が使えるか調べる
// Param	: SAVE_SRAM か SAVE_CARD
//			: 空きのバイト数を受け取るポインタ
// Return	: SAVE_OK か SAVE_NO_CARD か SAVE_NOT_FORMATTED か SAVE_ERROR
//--------------------------------------------------------------------------------------------------
int saveCheck(int drive, int *freeBytes)
{
	unsigned int psw;
	int result;

	psw = irq_disable();
	result = fsys_diskfree((const unsigned char *)sDrive[drive]);
	irq_restore(psw);

	*freeBytes = (result < 0) ? 0 : result;
	return (ToResult(result));
}
//--------------------------------------------------------------------------------------------------
// saveFormat
// Desc		: 初期化する。ほかのゲームのデータも、全部消える。呼ぶ前に、必ず確かめること
// Param	: SAVE_SRAM か SAVE_CARD
// Return	: SAVE_*
//--------------------------------------------------------------------------------------------------
int saveFormat(int drive)
{
	BPB bpb;
	unsigned int psw;
	int result;

	// 初期化されていないカードでも、大きさから決めた形が bpb に入る。それを書いてから、初期化する
	psw = irq_disable();
	result = fsys_ctrl((const unsigned char *)sDrive[drive], CTRL_BPBGET, (unsigned char *)&bpb, 0);
	if ((result >= 0) || (result == NOT_FMT)) {
		result = fsys_ctrl((const unsigned char *)sDrive[drive], CTRL_BPBSET, (unsigned char *)&bpb, 0);
	}
	if (result >= 0) {
		result = fsys_format((const unsigned char *)sDrive[drive], (const unsigned char *)FSYS_FORMAT_ID);
	}
	irq_restore(psw);
	return (ToResult(result));
}
//--------------------------------------------------------------------------------------------------
// saveRead
// Desc		: 読む
// Param	: SAVE_SRAM か SAVE_CARD
//			: スロットの番号
//			: 読む先。SAVE_OK のときだけ書き換える
//			: データのバイト数（SAVE_DATA_MAX まで）
// Return	: SAVE_*
//--------------------------------------------------------------------------------------------------
int saveRead(int drive, int slot, void *data, int size)
{
	char path[FSYS_PATH_MAX];
	unsigned int psw;
	int result;

	psw = irq_disable();
	Recover(drive, slot, size);
	MakePath(path, drive, slot, FILE_DATA);
	result = ReadFile(path, &sWork, size);
	irq_restore(psw);

	if (result == SAVE_OK) {
		CopyBytes((unsigned char *)data, sWork.data, size);
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// saveWrite
// Desc		: 書く。前のデータがあれば、置き換える
// Param	: SAVE_SRAM か SAVE_CARD
//			: スロットの番号
//			: データ
//			: データのバイト数（SAVE_DATA_MAX まで）
// Return	: SAVE_*。SAVE_OK 以外なら、前のデータは残っている
//--------------------------------------------------------------------------------------------------
int saveWrite(int drive, int slot, const void *data, int size)
{
	unsigned int psw;
	int result;

	psw = irq_disable();
	result = Write(drive, slot, data, size);
	irq_restore(psw);
	return (result);
}
//--------------------------------------------------------------------------------------------------
// saveDelete
// Desc		: 消す
// Param	: SAVE_SRAM か SAVE_CARD
//			: スロットの番号
// Return	: SAVE_*
//--------------------------------------------------------------------------------------------------
int saveDelete(int drive, int slot)
{
	char path[FSYS_PATH_MAX];
	unsigned int psw;
	int result;

	psw = irq_disable();
	MakePath(path, drive, slot, FILE_NEW);
	fsys_delete((const unsigned char *)path);			// あれば、先に消す。残すと、次に読んだときに戻ってくる
	MakePath(path, drive, slot, FILE_DATA);
	result = fsys_delete((const unsigned char *)path);
	irq_restore(psw);
	return (ToResult(result));
}
//--------------------------------------------------------------------------------------------------
// saveNeed
// Desc		: 書くのに要る空きを調べる
// Param	: SAVE_SRAM か SAVE_CARD
//			: データのバイト数
// Return	: バイト数。0 なら、分からない
//--------------------------------------------------------------------------------------------------
int saveNeed(int drive, int size)
{
	unsigned int psw;
	int need;

	psw = irq_disable();
	need = Need(drive, size);
	irq_restore(psw);
	return ((need < 0) ? 0 : need);
}
