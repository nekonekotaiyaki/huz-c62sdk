//--------------------------------------------------------------------------------------------------
// File		: sound.h
// Desc		: 効果音のラッパー。PSG の1チャンネルだけを使う
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__SAVE_SOUND_H__
#define	__SAVE_SOUND_H__

#define	SOUND_FISH			(0)		// 魚を拾った
#define	SOUND_CURSOR		(1)		// 選ぶところを動かした
#define	SOUND_DECIDE		(2)
#define	SOUND_CANCEL		(3)
#define	SOUND_ERROR			(4)		// できない
#define	SOUND_DONE			(5)		// セーブやロードが終わった

void soundInit(void);
void soundExit(void);
void soundPlay(int no);
void soundUpdate(void);

#endif	// __SAVE_SOUND_H__
