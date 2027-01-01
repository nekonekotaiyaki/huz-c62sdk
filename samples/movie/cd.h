//--------------------------------------------------------------------------------------------------
// File		: cd.h
// Desc		: CD を読む。セクターの番号は、データのトラックの先頭から数える（1セクターは 2048 バイト）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__MOVIE_CD_H__
#define	__MOVIE_CD_H__

#define	CD_SECTOR_SIZE		(2048)

// 結果
#define	CD_OK				(0)
#define	CD_BUSY				(1)			// 読んでいる途中
#define	CD_ERROR			(-1)
#define	CD_NO_DISC			(-2)		// 入っていない
#define	CD_NO_DATA			(-3)		// データのトラックがない

int cdInit(void);													// ディスクを調べる
int cdRead(int sector, void *data, int count);						// メインメモリに読む。終わるまで戻らない
int cdStartKram(int sector, unsigned int address, int count);		// KRAM に読み始める。すぐ戻る。address はワード
int cdPoll(void);													// KRAM に読み終わったか調べる

#endif	// __MOVIE_CD_H__
