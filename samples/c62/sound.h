//--------------------------------------------------------------------------------------------------
// File		: sound.h
// Desc		: 音のラッパー
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62_SOUND_H__
#define	__C62_SOUND_H__

// 短い曲
#define	SOUND_START			(0)
#define	SOUND_GOOD			(1)
#define	SOUND_BAD			(2)
#define	SOUND_END			(3)

void soundInit(void);
void soundExit(void);
void soundTick(void);			// タイマーの割り込みから呼ぶ

void soundPlay(int no);
void soundChuff(int volume);	// 煙突の「シュッ」を1回。volume は 0〜31
void soundWhistle(int isOn);
void soundBrake(int volume);	// きしむ音。0 で止まる

#endif	// __C62_SOUND_H__
