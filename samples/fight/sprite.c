//--------------------------------------------------------------------------------------------------
// File		: sprite.c
// Desc		: スプライトの表を、HuC6270 ごとに作る
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/sup.h>
#include "file.h"
#include "screen.h"
#include "sprite.h"

#define	SPRITE_MAX			(32)			// 1個で使う枚数。チップの上限は 64
#define	SPRITE_WORDS		(4)
#define	SPRITE_X			(32)			// 画面の左上の座標
#define	SPRITE_Y			(64)
#define	SPRITE_FRONT		(0x0080)		// HuC6261 に、スプライトとして渡す印
#define	SPRITE_WIDE			(0x0100)		// 幅が 32。なければ 16
#define	SPRITE_FLIP_X		(0x0800)

// .frm の目次。フォームごとに2つ
#define	FORM_FIRST			(0)				// 最初のスプライト
#define	FORM_COUNT			(1)				// 枚数
#define	FORM_ENTRY			(2)

// .frm のスプライト。1枚に4つ。表と同じ並び
#define	FORM_Y				(0)
#define	FORM_X				(1)
#define	FORM_PATTERN		(2)
#define	FORM_ATTRIBUTE		(3)
#define	PATTERN_IN_PLANE	(0x7F)			// 番号の、128×128 の面の中の分

static unsigned short sTables[SCREEN_CHIPS][SPRITE_MAX][SPRITE_WORDS];
static int sCounts[SCREEN_CHIPS];

//--------------------------------------------------------------------------------------------------
// spriteBegin
// Desc		: 表を空にする。毎フレーム、最初に呼ぶ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void spriteBegin(void)
{
	sCounts[SCREEN_FRONT] = 0;
	sCounts[SCREEN_BACK] = 0;
}
//--------------------------------------------------------------------------------------------------
// spriteForm
// Desc		: フォームを1つ置く。先に置いたものが、手前になる。画面の外のものと、入りきらないものは、足さない
//			: フォームは、128×128 の面の1つに収まっていること。その面をどこに送ったかを、pattern で渡す
// Param	: チップ
//			: .frm
//			: フォームの番号
//			: 基準の点の X
//			: 基準の点の Y
//			: 面を置いた場所の番号（SPRITE_PATTERN）
//			: 左右を反対にするなら 0 以外
// Return	: なし
//--------------------------------------------------------------------------------------------------
void spriteForm(int chip, const unsigned short *file, int form, int x, int y, int pattern, int isFlip)
{
	const unsigned short *entry;
	const unsigned short *from;
	unsigned short *to;
	int attribute;
	int wide;
	int dx;
	int i;

	entry = file + FILE_HEAD_WORDS + form * FORM_ENTRY;
	from = file + FILE_HEAD_WORDS + file[FILE_HEAD_COUNT] * FORM_ENTRY + entry[FORM_FIRST] * SPRITE_WORDS;
	for (i = 0; i < entry[FORM_COUNT]; i++, from += SPRITE_WORDS) {
		attribute = from[FORM_ATTRIBUTE];
		wide = ((attribute & SPRITE_WIDE) != 0) ? 32 : 16;
		dx = (short)from[FORM_X];
		if (isFlip) {
			dx = -dx - wide;				// 基準の点をはさんで、反対側へ。1枚ずつの絵も裏返す
			attribute ^= SPRITE_FLIP_X;
		}
		dx += x;
		if ((dx <= -wide) || (dx >= SCREEN_WIDTH) || (sCounts[chip] >= SPRITE_MAX)) {
			continue;
		}
		to = sTables[chip][sCounts[chip]];
		to[0] = y + (short)from[FORM_Y] + SPRITE_Y;
		to[1] = dx + SPRITE_X;
		to[2] = pattern + (from[FORM_PATTERN] & PATTERN_IN_PLANE);
		to[3] = attribute | SPRITE_FRONT;
		sCounts[chip]++;
	}
}
//--------------------------------------------------------------------------------------------------
// spriteSend
// Desc		: 表を、2個の VRAM に送る。使わなかったところは、画面の外（Y が 0）に置く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void spriteSend(void)
{
	int chip;
	int i;

	for (chip = 0; chip < SCREEN_CHIPS; chip++) {
		for (i = sCounts[chip]; i < SPRITE_MAX; i++) {
			sTables[chip][i][0] = 0;
		}
		sup_write_vram(chip, SCREEN_VRAM_SAT, sTables[chip][0], SPRITE_MAX * SPRITE_WORDS);
	}
}
