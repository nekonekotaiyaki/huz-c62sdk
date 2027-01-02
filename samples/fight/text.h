//--------------------------------------------------------------------------------------------------
// File		: text.h
// Desc		: 字と枠。ROM のフォント（12ドット）で、日本語を出す
//			: 画面の座標と大きさは、タイル（8x8）の数。字は、縦に2タイル使う
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_TEXT_H__
#define	__FIGHT_TEXT_H__

// 画面の大きさ
#define	TEXT_W				(32)
#define	TEXT_H				(30)
#define	TEXT_LINE_H			(2)			// 1行の高さ

// 色
#define	TEXT_NORMAL			(0)
#define	TEXT_TITLE			(1)
#define	TEXT_DIM			(2)			// 選べないもの
#define	TEXT_SELECT			(3)			// 選んでいるもの
#define	TEXT_WARN			(4)
#define	TEXT_COLOR_COUNT	(5)

#define	TEXT_SIZE			(44)		// 1行の文字列のバイト数。終わりの 0 を含む

void textInit(void);
void textClear(int x, int y, int w, int h);								// 透明に戻す
void textWindow(int x, int y, int w, int h, int color);					// 枠
void textLine(int x, int y, int w, int color, const char *text);		// 1行。後ろの板も描く

// 文字列を組み立てる。足したあとの、終わりの 0 のところを返す
char *textAdd(char *p, const char *text);
char *textAddNumber(char *p, int value, int digits, char space);		// digits に足りない分は、space で埋める

#endif	// __FIGHT_TEXT_H__
