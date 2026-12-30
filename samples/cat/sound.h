//--------------------------------------------------------------------------------------------------
// File		: sound.h
// Desc		: 効果音のラッパー。PSG の1チャンネルだけを使う
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__CAT_SOUND_H__
#define	__CAT_SOUND_H__

#define	SOUND_CATCH			(0)		// 魚を取った
#define	SOUND_GOLD			(1)		// 金の魚を取った
#define	SOUND_MISS			(2)		// 魚を落とした
#define	SOUND_START			(3)
#define	SOUND_OVER			(4)

void soundInit(void);
void soundExit(void);
void soundPlay(int no);
void soundUpdate(void);

#endif	// __CAT_SOUND_H__
