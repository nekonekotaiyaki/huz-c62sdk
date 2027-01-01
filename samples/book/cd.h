//--------------------------------------------------------------------------------------------------
// File		: cd.h
// Desc		: CD を、メインメモリに読む。セクターの番号は、データのトラックの先頭から数える（1セクターは 2048 バイト）
//			: 読む先は、セクターの大きさ（2048 バイト）の倍数だけ、空けておくこと
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__BOOK_CD_H__
#define	__BOOK_CD_H__

#define	CD_SECTOR_SIZE		(2048)

// 結果
#define	CD_OK				(0)
#define	CD_BUSY				(1)			// 読んでいる途中
#define	CD_ERROR			(-1)
#define	CD_NO_DISC			(-2)		// 入っていない
#define	CD_NO_DATA			(-3)		// データのトラックがない

int cdInit(void);									// ディスクを調べる

// 終わるまで戻らない読み方。小さいファイルや、画面が止まってもよいとき
int cdRead(int sector, void *data, int count);

// 少しずつ読む読み方。cdStart のあと、cdUpdate を、CD_BUSY でなくなるまで、毎フレーム呼ぶ
void cdStart(int sector, void *data, int count);
int cdUpdate(void);
int cdGetCount(void);								// 読めたセクターの数

#endif	// __BOOK_CD_H__
