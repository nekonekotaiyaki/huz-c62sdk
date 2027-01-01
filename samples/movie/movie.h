//--------------------------------------------------------------------------------------------------
// File		: movie.h
// Desc		: .mix（huz-c62tool の movieconv mix が作る、動画と音を混ぜたファイル）を、CD から読みながら再生する
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__MOVIE_MOVIE_H__
#define	__MOVIE_MOVIE_H__

// 再生の状態
#define	MOVIE_PLAYING		(0)
#define	MOVIE_END			(1)			// 終わりまで再生した
#define	MOVIE_ERROR			(-1)

typedef struct _MOVIESTATUS {
	int	frame;							// 出しているコマ
	int	count;							// 全部のコマの数
	int	buffer;							// KRAM にたまっている、まだ使っていないデータ（バイト）
	int	late;							// コマが間に合わなかった時間（1/60 秒単位）
} MOVIESTATUS;

int movieOpen(int sector);				// 開く。0 なら成功。sector は、CD の中の位置
int movieLoad(void);					// 最初の分を、KRAM にためる。終わるまで戻らない。0 なら成功
void movieStart(void);					// 始める。movieLoad のあと、垂直帰線期間に呼ぶ
int movieUpdate(void);					// 1/60 秒に1回、垂直帰線期間に呼ぶ。MOVIE_* を返す
void movieStop(void);
void movieGetStatus(MOVIESTATUS *status);

#endif	// __MOVIE_MOVIE_H__
