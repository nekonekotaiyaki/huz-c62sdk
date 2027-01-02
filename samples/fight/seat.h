//--------------------------------------------------------------------------------------------------
// File		: seat.h
// Desc		: VRAM の席。2頭の 45 ポーズは、1個の VRAM（128KB）にも入りきらないので、要るものだけを、席に座らせる
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_SEAT_H__
#define	__FIGHT_SEAT_H__

void seatInit(void);					// 全部の席を空ける

// ポーズを、そのチップの VRAM に置いて、場所の番号（SPRITE_PATTERN）を返す。もう座っていれば、何も送らない
int seatGet(int chip, const unsigned short *const *ssg, const unsigned short *frm, int form);

int seatSent(void);						// 前に呼んでから、送ったワード数

#endif	// __FIGHT_SEAT_H__
