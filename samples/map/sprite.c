//--------------------------------------------------------------------------------------------------
// File		: sprite.c
// Desc		: スプライトの表を作る
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/sup.h>
#include "file.h"
#include "sprite.h"

#define	SPRITE_MAX			(64)
#define	SPRITE_WORDS		(4)
#define	SPRITE_X			(32)			// 画面の左上の座標
#define	SPRITE_Y			(64)
#define	SPRITE_FRONT		(0x0080)		// BG より手前
#define	SPRITE_WIDE			(0x0100)		// 幅が 32。なければ 16
#define	SPRITE_FLIP_X		(0x0800)
#define	SPRITE_RIGHT		(256)			// これより右は、画面の外
#define	SPRITE_LEFT			(-32)			// これより左も、画面の外

// .frm の目次。フォームごとに2つ
#define	FORM_FIRST			(0)				// 最初のスプライト
#define	FORM_COUNT			(1)				// 枚数
#define	FORM_ENTRY			(2)

// .frm のスプライト。1枚に4つ。表と同じ並び
#define	FORM_Y				(0)
#define	FORM_X				(1)
#define	FORM_PATTERN		(2)
#define	FORM_ATTRIBUTE		(3)

static unsigned short sTable[SPRITE_MAX][SPRITE_WORDS];
static int sCount;

//--------------------------------------------------------------------------------------------------
// spriteBegin
// Desc		: 表を空にする。毎フレーム、最初に呼ぶ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void spriteBegin(void)
{
	sCount = 0;
}
//--------------------------------------------------------------------------------------------------
// spriteAdd
// Desc		: 1枚足す。先に足したものが、手前になる。画面の外のものと、入りきらないものは、足さない
// Param	: X
//			: Y
//			: 番号（表に書く形）
//			: 属性
// Return	: なし
//--------------------------------------------------------------------------------------------------
void spriteAdd(int x, int y, int pattern, int attribute)
{
	unsigned short *sprite;

	if ((sCount >= SPRITE_MAX) || (x <= SPRITE_LEFT) || (x >= SPRITE_RIGHT)) {
		return;
	}
	sprite = sTable[sCount];
	sprite[0] = y + SPRITE_Y;
	sprite[1] = x + SPRITE_X;
	sprite[2] = pattern;
	sprite[3] = attribute | SPRITE_FRONT;
	sCount++;
}
//--------------------------------------------------------------------------------------------------
// spriteForm
// Desc		: フォームを1つ置く。何枚のスプライトでできているかは、気にしなくてよい
// Param	: .frm
//			: フォームの番号
//			: 基準の点の X
//			: 基準の点の Y
//			: キャラジェネを置いた場所の番号（SPRITE_PATTERN）
//			: 左右を反対にするなら 1
// Return	: なし
//--------------------------------------------------------------------------------------------------
void spriteForm(const unsigned short *file, int form, int x, int y, int pattern, int isFlip)
{
	const unsigned short *entry;
	const unsigned short *sprite;
	int attribute;
	int dx;
	int i;

	entry = file + FILE_HEAD_WORDS + form * FORM_ENTRY;
	sprite = file + FILE_HEAD_WORDS + file[FILE_HEAD_COUNT] * FORM_ENTRY + entry[FORM_FIRST] * SPRITE_WORDS;
	for (i = 0; i < entry[FORM_COUNT]; i++) {
		dx = (short)sprite[FORM_X];
		attribute = sprite[FORM_ATTRIBUTE];
		if (isFlip) {
			// 基準の点をはさんで、反対側へ。1枚ずつの絵も裏返す
			dx = -dx - (((attribute & SPRITE_WIDE) != 0) ? 32 : 16);
			attribute ^= SPRITE_FLIP_X;
		}
		spriteAdd(x + dx, y + (short)sprite[FORM_Y], pattern + sprite[FORM_PATTERN], attribute);
		sprite += SPRITE_WORDS;
	}
}
//--------------------------------------------------------------------------------------------------
// spriteSend
// Desc		: 表を VRAM に送る。使わなかったところは、画面の外（Y が 0）に置く。帰線期間に呼ぶ
// Param	: チップ
//			: VRAM のアドレス
// Return	: なし
//--------------------------------------------------------------------------------------------------
void spriteSend(int chip, int address)
{
	int i;

	for (i = sCount; i < SPRITE_MAX; i++) {
		sTable[i][0] = 0;
	}
	sup_write_vram(chip, address, sTable[0], SPRITE_MAX * SPRITE_WORDS);
}
