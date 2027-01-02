//--------------------------------------------------------------------------------------------------
// File		: screen.h
// Desc		: 画面。HuC6270 の2個を、両方とも表示に使う
//			: 0番（上位）は、どの点でも1番（下位）より手前に出る。これは、チップの決まりで変えられない
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_SCREEN_H__
#define	__FIGHT_SCREEN_H__

#define	SCREEN_WIDTH		(256)
#define	SCREEN_HEIGHT		(240)

#define	SCREEN_FRONT		(0)			// 上位の HuC6270
#define	SCREEN_BACK			(1)			// 下位
#define	SCREEN_CHIPS		(2)

// パレットの番号
#define	SCREEN_PALETTE_KING		(0)
#define	SCREEN_PALETTE_TEXT		(256)
#define	SCREEN_PALETTE_SPRITE	(384)
#define	SCREEN_SPRITE_SHADOW	(3)			// 影のパレット（スプライトの何本目か）。これだけ、セロファンをかける

// VRAM（ワード）。0x1000 ずつに区切って使う。スプライトの表は、2個とも同じ場所に置く
#define	SCREEN_VRAM_MAP		(0x0000)	// 32 × 32
#define	SCREEN_VRAM_SAT		(0x0400)	// スプライトの表
#define	SCREEN_VRAM_BLANK	(0x0500)	// 透明のタイル
#define	SCREEN_VRAM_PARTS	(0x0600)	// 枠の部品
#define	SCREEN_VRAM_BAR		(0x0700)	// 体力の棒の部品
#define	SCREEN_VRAM_TEXT	(0x1000)	// 字。0番だけ
#define	SCREEN_VRAM_EFFECT(chip)	(((chip) == SCREEN_FRONT) ? 0x5000 : 0x1000)	// 影、火花、土煙。4096 ワード。ここから後ろは、seat.c が使う

void screenInit(void);
void screenExit(void);
void screenWait(void);					// 次の垂直帰線期間まで待つ
void screenSync(void);					// 過ぎた時間を忘れる。長くかかる処理のあとに呼ぶ
int screenIdle(void);					// 前の画面で、CPU が何もしないで待っていた時間（0〜100）
void screenShowChip(int chip, int isShow);	// スプライトを出すか

#endif	// __FIGHT_SCREEN_H__
