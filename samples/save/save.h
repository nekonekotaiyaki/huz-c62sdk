//--------------------------------------------------------------------------------------------------
// File		: save.h
// Desc		: セーブデータの読み書き。画面のことは知らない（画面は saveui.c）
//			: ほかのゲームで使うときは、save.c の SAVE_DIR と SAVE_ID を変える
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__SAVE_SAVE_H__
#define	__SAVE_SAVE_H__

// 保存する場所
#define	SAVE_SRAM			(0)			// 本体
#define	SAVE_CARD			(1)
#define	SAVE_DRIVE_COUNT	(2)

#define	SAVE_SLOT_COUNT		(3)
#define	SAVE_DATA_MAX		(256)		// 1つに保存できるバイト数の上限

// 結果
#define	SAVE_OK				(0)
#define	SAVE_EMPTY			(1)			// データがない
#define	SAVE_BROKEN			(2)			// データが壊れている
#define	SAVE_FULL			(3)			// 空きが足りない
#define	SAVE_NO_CARD		(4)			// 差さっていない
#define	SAVE_NOT_FORMATTED	(5)			// 初期化されていない
#define	SAVE_ERROR			(6)			// そのほか

void saveInit(void);

// 場所
int saveCheck(int drive, int *freeBytes);			// 使えるか調べる。空きのバイト数も返す
int saveFormat(int drive);							// 初期化する。ほかのゲームのデータも、全部消える

// データ。size は、いつも同じ大きさにする
int saveRead(int drive, int slot, void *data, int size);
int saveWrite(int drive, int slot, const void *data, int size);
int saveDelete(int drive, int slot);
int saveNeed(int drive, int size);					// 書くのに要る空きのバイト数

#endif	// __SAVE_SAVE_H__
