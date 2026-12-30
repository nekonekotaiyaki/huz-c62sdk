//--------------------------------------------------------------------------------------------------
// File		: soundbox.h
// Desc		: HuC6230（SOUND BOX）。3つの部品が入っている
//   SOUNDBOX_PSG_*   : PSG（6チャンネル）
//   SOUNDBOX_ADPCM_* : ADPCM（2チャンネル）。データは KRAM に置いて、KING_KS_* で送る
//   SOUNDBOX_CD_*    : CD の音の大きさ
// 書くだけのチップ
// 名前の後ろの < > は、マニュアルでの呼び名
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_SOUNDBOX_H__
#define	__HUZ_SOUNDBOX_H__

void soundbox_write_reg(int reg, unsigned char data);

// 選んでいるチャンネルに、波形（32個）を書く。チャンネルの音は止まる
void soundbox_write_psg_wave(const unsigned char *wave);

// レジスタ: PSG。SOUNDBOX_PSG_CHANNEL で選んだチャンネルに効く
#define	SOUNDBOX_PSG_CHANNEL		(0x00)	// <R00> 0〜5
#define	SOUNDBOX_PSG_MAIN_VOLUME	(0x02)	// <R01 LMAL/RMAL> 全体。左右4ビットずつ
#define	SOUNDBOX_PSG_FREQUENCY_L	(0x04)	// <R02 FRQ LOW>
#define	SOUNDBOX_PSG_FREQUENCY_H	(0x06)	// <R03 FRQ HIGH>
#define	SOUNDBOX_PSG_CONTROL		(0x08)	// <R04 AL>
#define	SOUNDBOX_PSG_VOLUME			(0x0A)	// <R05 LAL/RAL> 左右4ビットずつ
#define	SOUNDBOX_PSG_WAVE			(0x0C)	// <R06 WAVE> 波形。5ビットを32個、続けて書く
#define	SOUNDBOX_PSG_NOISE			(0x0E)	// <R07 NOISE> チャンネル4 と 5 だけ
#define	SOUNDBOX_PSG_LFO_FREQUENCY	(0x10)	// <R08 LFO FRQ>
#define	SOUNDBOX_PSG_LFO_CONTROL	(0x12)	// <R09 LFO CTL>

// レジスタ: ADPCM と CD
#define	SOUNDBOX_ADPCM_CONTROL		(0x20)	// <R10>
#define	SOUNDBOX_ADPCM_VOLUME_L0	(0x22)	// <R11 ADPCM#1 左> 音量は、どれも 0〜63
#define	SOUNDBOX_ADPCM_VOLUME_R0	(0x24)	// <R12 ADPCM#1 右>
#define	SOUNDBOX_ADPCM_VOLUME_L1	(0x26)	// <R13 ADPCM#2 左>
#define	SOUNDBOX_ADPCM_VOLUME_R1	(0x28)	// <R14 ADPCM#2 右>
#define	SOUNDBOX_CD_VOLUME_L		(0x2A)	// <R15 PCM 左>
#define	SOUNDBOX_CD_VOLUME_R		(0x2C)	// <R16 PCM 右>

// SOUNDBOX_PSG_MAIN_VOLUME、SOUNDBOX_PSG_VOLUME
#define	SOUNDBOX_PSG_LR(left, right)	(((left) << 4) | (right))	// 0〜15

// SOUNDBOX_PSG_CONTROL。下位5ビットは、音量（0〜31）
#define	SOUNDBOX_PSG_ON				(0x80)
#define	SOUNDBOX_PSG_DIRECT			(0x40)	// <DDA> 波形の代わりに、書いた値をそのまま出す

// SOUNDBOX_PSG_NOISE。下位5ビットは、音の高さ
#define	SOUNDBOX_PSG_NOISE_ON		(0x80)	// <NOISE ENABLE>

// SOUNDBOX_ADPCM_CONTROL。速さは、KING_KS_CONTROL と合わせる
#define	SOUNDBOX_ADPCM_32KHZ		(0x00)	// <DIV>
#define	SOUNDBOX_ADPCM_16KHZ		(0x01)	// <DIV>
#define	SOUNDBOX_ADPCM_8KHZ			(0x02)	// <DIV>
#define	SOUNDBOX_ADPCM_4KHZ			(0x03)	// <DIV>
#define	SOUNDBOX_ADPCM_LINEAR0		(0x04)	// 間をなめらかにつなぐ
#define	SOUNDBOX_ADPCM_LINEAR1		(0x08)
#define	SOUNDBOX_ADPCM_RESET0		(0x10)	// <RST ADP#1>
#define	SOUNDBOX_ADPCM_RESET1		(0x20)	// <RST ADP#2>

#endif	// __HUZ_SOUNDBOX_H__
