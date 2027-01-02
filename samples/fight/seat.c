//--------------------------------------------------------------------------------------------------
// File		: seat.c
// Desc		: VRAM の席
//			: 1席は 4096 ワードで、huz-ace の 128×128 の面が、ちょうど1つ入る。席がなければ、一番長く使っていないポーズに、立ってもらう
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/sup.h>
#include "file.h"
#include "screen.h"
#include "seat.h"
#include "sprite.h"

#define	SEAT_WORDS			(0x1000)
#define	SEAT_MAX			(14)
#define	VRAM_WORDS			(0x10000)
#define	CELL_WORDS			(64)			// 16×16 の1つ

// .frm。フォームごとの目次が2つ、スプライト1枚が4つ
#define	FORM_ENTRY			(2)
#define	SPRITE_WORDS		(4)
#define	FORM_PATTERN		(2)
#define	FORM_ATTRIBUTE		(3)
#define	SPRITE_WIDE			(0x0100)		// 幅が 32。なければ 16

// .frm のスプライトの番号。下から、面の中、何番目の面か、何枚目の .ssg か
#define	PATTERN_PLANE(pattern)	((pattern) & 0x0F80)
#define	PATTERN_NO(pattern)		(((pattern) & 0x0FFF) >> 1)
#define	PATTERN_FILE(pattern)	((pattern) >> 12)

typedef struct _SEAT {
	const unsigned short *frm;				// 誰の。空いていれば 0
	int form;								// どのポーズ
	unsigned int used;						// 最後に使ったとき
} SEAT;

static SEAT sSeats[SCREEN_CHIPS][SEAT_MAX];
static const int sCounts[SCREEN_CHIPS] = { 10, 14 };		// 0番は、字にも VRAM を使うので、4つ少ない
static unsigned int sClock;
static int sSent;

static void Load(int chip, int address, const unsigned short *const *ssg, const unsigned short *frm, int form);

//--------------------------------------------------------------------------------------------------
// Load
// Desc		: ポーズの絵を送る。スプライトで使っているところだけを、面の中の同じ場所へ
// Param	: チップ
//			: 席の VRAM のアドレス
//			: .ssg の並び
//			: .frm
//			: フォームの番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Load(int chip, int address, const unsigned short *const *ssg, const unsigned short *frm, int form)
{
	static const unsigned char heights[4] = { 1, 2, 2, 4 };		// 属性の、高さの2ビット
	const unsigned short *entry;
	const unsigned short *sprite;
	int pattern;
	int words;
	int i;

	entry = frm + FILE_HEAD_WORDS + form * FORM_ENTRY;
	sprite = frm + FILE_HEAD_WORDS + frm[FILE_HEAD_COUNT] * FORM_ENTRY + entry[0] * SPRITE_WORDS;
	for (i = 0; i < entry[1]; i++) {
		pattern = sprite[FORM_PATTERN];
		// 32 ドット幅なら、2つずつ続いている。16 ドット幅は、絵が1つおきに並ぶので、最後の1つが要らないだけ
		words = heights[(sprite[FORM_ATTRIBUTE] >> 12) & 3] * 2 * CELL_WORDS;
		if ((sprite[FORM_ATTRIBUTE] & SPRITE_WIDE) == 0) {
			words -= CELL_WORDS;
		}
		sup_write_vram(chip, address + (PATTERN_NO(pattern & ~PATTERN_PLANE(pattern)) * CELL_WORDS),
			ssg[PATTERN_FILE(pattern)] + FILE_HEAD_WORDS + PATTERN_NO(pattern) * CELL_WORDS, words);
		sSent += words;
		sprite += SPRITE_WORDS;
	}
}
//--------------------------------------------------------------------------------------------------
// seatInit
// Desc		: 全部の席を空ける
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void seatInit(void)
{
	int chip;
	int i;

	for (chip = 0; chip < SCREEN_CHIPS; chip++) {
		for (i = 0; i < SEAT_MAX; i++) {
			sSeats[chip][i].frm = 0;
			sSeats[chip][i].used = 0;
		}
	}
	sClock = 0;
	sSent = 0;
}
//--------------------------------------------------------------------------------------------------
// seatGet
// Desc		: ポーズを、そのチップの VRAM に置く。もう座っていれば、何も送らない
//			: 今映っているポーズは、使ったばかりなので、立たされることはない。だから、いつ送っても画面は乱れない
// Param	: チップ
//			: .ssg の並び
//			: .frm
//			: フォームの番号
// Return	: 場所の番号（SPRITE_PATTERN）
//--------------------------------------------------------------------------------------------------
int seatGet(int chip, const unsigned short *const *ssg, const unsigned short *frm, int form)
{
	SEAT *seat;
	int address;
	int oldest;
	int i;

	sClock++;
	oldest = 0;
	for (i = 0; i < sCounts[chip]; i++) {
		seat = &sSeats[chip][i];
		if ((seat->frm == frm) && (seat->form == form)) {
			break;
		}
		if (seat->used < sSeats[chip][oldest].used) {
			oldest = i;
		}
	}
	if (i == sCounts[chip]) {
		i = oldest;
	}
	seat = &sSeats[chip][i];
	address = VRAM_WORDS - (i + 1) * SEAT_WORDS;		// 後ろから使う
	if ((seat->frm != frm) || (seat->form != form)) {
		Load(chip, address, ssg, frm, form);
		seat->frm = frm;
		seat->form = form;
	}
	seat->used = sClock;
	return (SPRITE_PATTERN(address));
}
//--------------------------------------------------------------------------------------------------
// seatSent
// Desc		: 前に呼んでから、VRAM に送ったワード数
// Param	: なし
// Return	: ワード数
//--------------------------------------------------------------------------------------------------
int seatSent(void)
{
	int sent;

	sent = sSent;
	sSent = 0;
	return (sent);
}
