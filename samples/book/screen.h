//--------------------------------------------------------------------------------------------------
// File		: screen.h
// Desc		: 画面。手前から、HuC6270 のスプライト（機関車と煙）、BG（字と線路）、KING の BG0（絵）
//			: 絵は、KRAM の2つのページに1枚ずつ置ける。出していないほうに送って、終わったら入れ替える
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__BOOK_SCREEN_H__
#define	__BOOK_SCREEN_H__

#define	SCREEN_W			(256)
#define	SCREEN_H			(240)

#define	SCREEN_PALETTE_TEXT	(0)
#define	SCREEN_PALETTE_LOCO	(128)

// HuC6270 の VRAM（ワード）
#define	SCREEN_VRAM_MAP		(0x0000)	// 32 × 32
#define	SCREEN_VRAM_BLANK	(0x0500)	// 透明のタイル
#define	SCREEN_VRAM_PARTS	(0x0600)	// 枠の部品
#define	SCREEN_VRAM_RAIL	(0x0700)	// 線路のタイル。上と下
#define	SCREEN_VRAM_TEXT	(0x1000)	// 字。画面のタイルの1つずつに、1つ
#define	SCREEN_VRAM_LOCO	(0x5000)	// スプライトの絵
#define	SCREEN_VRAM_SMOKE	(0x5200)
#define	SCREEN_VRAM_SAT		(0x5800)	// スプライトの表

void screenInit(void);
void screenExit(void);
int screenWait(void);											// 次の垂直帰線期間まで待つ。間に合わなかったフレームの数を返す
void screenRail(int x, int y, int w);							// 線路を描く。タイルの数で
void screenLoco(int x, int y, int step);						// 機関車を出す。次の screenWait まで
void screenSmoke(int x, int y, int size);						// 煙を出す
void screenSendPicture(const unsigned short *data, int y, int h);	// 絵の一部を、出していないほうのページに送る
void screenFlip(void);											// 絵を入れ替える。垂直帰線期間に呼ぶ

#endif	// __BOOK_SCREEN_H__
