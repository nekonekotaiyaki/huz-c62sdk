//--------------------------------------------------------------------------------------------------
// File		: screen.h
// Desc		: 画面。字は HuC6270 の BG、絵は KING の BG に出す
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__BG_SCREEN_H__
#define	__BG_SCREEN_H__

#define	SCREEN_PALETTE_KING	(0)			// KING の BG。ページごとに使う
#define	SCREEN_PALETTE_TEXT	(256)
#define	SCREEN_PALETTE_SPRITE	(384)		// スプライトは、字より奥に出す。そのスプライトは、HuC6261 では BG と同じ扱いになるので、番号は字のパレットから数える
#define	SCREEN_SPRITE_PALETTE	((SCREEN_PALETTE_SPRITE - SCREEN_PALETTE_TEXT) / 16)
#define	SCREEN_PRIORITY			NT_PRIORITY_SUP(6, 7, 1)	// HuC6270 が、いつも一番手前
#define	SCREEN_PALETTE_KING1	(416)		// KING の BG1

// HuC6270 の VRAM（ワード）
#define	SCREEN_VRAM_MAP		(0x0000)	// 32 × 32
#define	SCREEN_VRAM_SAT		(0x0400)	// スプライトの表
#define	SCREEN_VRAM_BLANK	(0x0500)	// 透明のタイル
#define	SCREEN_VRAM_PARTS	(0x0600)	// 枠の部品
#define	SCREEN_VRAM_TEXT	(0x1000)	// 字。画面のタイルの1つずつに、1つ
#define	SCREEN_VRAM_SPRITE	(0x5000)	// スプライトの絵。ページごとに使う

void screenInit(void);
void screenExit(void);
void screenWait(void);					// 次の垂直帰線期間まで待つ
void screenSetPlanes(int planes);		// 出す面（NT_SHOW_KING0 など）。字とは別
void screenShowText(int isShow);		// 字を出すか
void screenClearSprites(void);
void screenReset(void);					// ページが変えたものを、元に戻す
int screenIsText(void);					// 字を出しているか
void screenSync(void);					// 過ぎた時間を忘れる。長くかかる処理のあとに呼ぶ
int screenIdle(void);					// 前の画面で、CPU が何もしないで待っていた時間（0〜100）

#endif	// __BG_SCREEN_H__
