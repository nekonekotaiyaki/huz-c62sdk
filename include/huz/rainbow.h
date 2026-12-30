//--------------------------------------------------------------------------------------------------
// File		: rainbow.h
// Desc		: HuC6271（RAINBOW。動画と自然画）
// 書くだけのチップ。データは KRAM に置いて、KING_KR_* で送る
// 名前の後ろの < > は、マニュアルでの呼び名
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_RAINBOW_H__
#define	__HUZ_RAINBOW_H__

void rainbow_write_reg(int reg, unsigned char data);

// レジスタ
#define	RAINBOW_SCROLL_L	(0x00)	// <R00 SCX> 横のスクロール。下位8ビット
#define	RAINBOW_SCROLL_H	(0x02)	// <R00 SCX> 上位1ビット
#define	RAINBOW_CONTROL		(0x04)	// <R01>
#define	RAINBOW_NULL_RUN_Y	(0x08)	// <R02 NRY> データのない所の色
#define	RAINBOW_NULL_RUN_U	(0x0C)	// <R03 NRU>
#define	RAINBOW_NULL_RUN_V	(0x10)	// <R04 NRV>
#define	RAINBOW_H_SYNC		(0x14)	// <R05 HSR> 横の位置の調整

// RAINBOW_CONTROL
#define	RAINBOW_ENABLE		(0x01)	// <SRT> 0 にすると、リセット
#define	RAINBOW_WRAP		(0x02)	// <CHR> 横のスクロールを、端で折り返す
#define	RAINBOW_FILTER		(0x04)	// <FTS> ブロックの境目を、目立たなくする

#endif	// __HUZ_RAINBOW_H__
