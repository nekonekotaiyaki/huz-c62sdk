//--------------------------------------------------------------------------------------------------
// File		: sprite.h
// Desc		: スプライトの表を、HuC6270 ごとに作る
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_SPRITE_H__
#define	__FIGHT_SPRITE_H__

#define	SPRITE_PATTERN(address)	((address) >> 5)	// 絵を置いた VRAM のアドレスから、表に書く番号を作る

void spriteBegin(void);			// 毎フレーム、最初に呼ぶ
void spriteForm(int chip, const unsigned short *file, int form, int x, int y, int pattern, int isFlip);		// 先に置いたものが手前
void spriteSend(void);			// 2個の VRAM に送る。画面に出るのは、次の垂直帰線期間のあと

#endif	// __FIGHT_SPRITE_H__
