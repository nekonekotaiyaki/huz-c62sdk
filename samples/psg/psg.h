//--------------------------------------------------------------------------------------------------
// File		: psg.h
// Desc		: .psg（huz-mml で作った曲）を鳴らすドライバ
//			: psg.c と一緒に、ほかのアプリにも、そのまま持っていける
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__PSG_PSG_H__
#define	__PSG_PSG_H__

#define	PSG_TRACKS			(6)
#define	PSG_NOISE			(-1)		// psgFrequency の、ノイズの印

// 曲は、タイマーの割り込みで進む。始めたら、毎フレームすることはない
void psgInit(void);						// 割り込みは、アプリが irq_enable で許可する
void psgExit(void);
void psgPlay(const unsigned char *data);	// .psg の中身。鳴らしている間、置いたままにする
void psgStop(void);
int psgIsPlaying(void);

// 画面に出すときなどに
int psgFrequency(int track);			// 鳴っている音の、周波数レジスタの値。鳴っていなければ 0、ノイズなら PSG_NOISE
int psgCount(int track);				// 始めてから、音を出した回数。増えたら、新しい音

#endif	// __PSG_PSG_H__
