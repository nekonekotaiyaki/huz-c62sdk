//--------------------------------------------------------------------------------------------------
// File		: screen.h
// Desc		: 画面。HuC6270 の BG（字）だけを使う
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__PSG_SCREEN_H__
#define	__PSG_SCREEN_H__

#define	SCREEN_PALETTE_TEXT	(0)

// HuC6270 の VRAM（ワード）
#define	SCREEN_VRAM_MAP		(0x0000)	// 32 × 32
#define	SCREEN_VRAM_BLANK	(0x0500)	// 透明のタイル
#define	SCREEN_VRAM_PARTS	(0x0600)	// 枠の部品
#define	SCREEN_VRAM_TEXT	(0x1000)	// 字。画面のタイルの1つずつに、1つ

void screenInit(void);
void screenExit(void);
void screenWait(void);					// 次の垂直帰線期間まで待つ

#endif	// __PSG_SCREEN_H__
