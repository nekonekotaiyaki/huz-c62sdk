//--------------------------------------------------------------------------------------------------
// File		: draw.h
// Desc		: 描くためのラッパー
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__SAVE_DRAW_H__
#define	__SAVE_DRAW_H__

// HuC6261 のパレットの分け方
#define	DRAW_PALETTE_TEXT	(0)
#define	DRAW_PALETTE_SCENE	(128)
#define	DRAW_PALETTE_SPRITE	(256)

// HuC6270 の VRAM（ワード）
#define	DRAW_VRAM_MAP		(0x0000)	// 32 × 32
#define	DRAW_VRAM_SAT		(0x0400)	// スプライトの表
#define	DRAW_VRAM_BLANK		(0x0500)	// 透明のタイル
#define	DRAW_VRAM_PARTS		(0x0600)	// 枠の部品
#define	DRAW_VRAM_TEXT		(0x1000)	// 字。画面のタイルの1つずつに、1つ
#define	DRAW_VRAM_CAT		(0x5000)
#define	DRAW_VRAM_FISH		(0x5400)

void drawInit(void);
void drawExit(void);

// 景色を入れ替える（SCENE_*）。次に入れ替えるまで残る
void drawScene(int no);

// 毎フレーム描き直すもの。先に描いたほうが手前。座標は左上
void drawCat(int x, int y, int pose, int isLeft);
void drawFish(int x, int y);
void drawCursor(int x, int y);			// 字の枠より手前に出す魚。選んでいるところを指す

// 次のフレームまで待って、画面に出す
void drawUpdate(void);

#endif	// __SAVE_DRAW_H__
