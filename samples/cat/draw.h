//--------------------------------------------------------------------------------------------------
// File		: draw.h
// Desc		: 描くためのラッパー。ゲームは、これだけを使って、チップを知らない
//			: 中身は、draw_sup.c（HuC6270）と draw_aurora.c（HuC6273）の2つ。どちらかをリンクする
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__CAT_DRAW_H__
#define	__CAT_DRAW_H__

// 画面の大きさ
#define	DRAW_W				(256)
#define	DRAW_H				(240)

// 字の画面の大きさ（1文字は 8x8）
#define	DRAW_TEXT_W			(32)
#define	DRAW_TEXT_H			(30)

// 魚の種類
#define	DRAW_FISH			(0)
#define	DRAW_FISH_GOLD		(1)

// 取った魚を出しておく長さ（フレーム）
#define	DRAW_CATCH_FRAMES	(24)

void drawInit(void);
void drawExit(void);

// 毎フレーム描き直すもの。先に描いたほうが手前。座標は左上
void drawCat(int x, int y, int pose, int isLeft);
void drawFish(int x, int y, int kind, int time);
void drawHeart(int x, int y);

// 取った魚。time は、取ってからのフレーム数（0〜DRAW_CATCH_FRAMES - 1）
void drawCatch(int x, int y, int kind, int time);

// 1度書けば、消すまで残るもの。座標は文字の数
void drawText(int x, int y, const char *text);
void drawTextClear(void);

// 次のフレームまで待って、画面に出す
void drawUpdate(void);

#endif	// __CAT_DRAW_H__
