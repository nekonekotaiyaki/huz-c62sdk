//--------------------------------------------------------------------------------------------------
// File		: psg.h
// Desc		: .psg（huz-mml で作った曲と効果音）を鳴らすドライバ
//			: psg.c と一緒に、ほかのアプリにも、そのまま持っていける
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__PSG_PSG_H__
#define	__PSG_PSG_H__

#define	PSG_TRACKS			(6)
#define	PSG_NOISE			(-1)		// psgFrequency の、ノイズの印

// 曲と効果音は、タイマーの割り込みで進む。始めたら、毎フレームすることはない
void psgInit(void);						// 割り込みは、アプリが irq_enable で許可する
void psgExit(void);

// 曲。data は .psg の中身。鳴らしている間、置いたままにする
void psgPlay(const unsigned char *data);
void psgStop(void);						// 効果音は、最後まで鳴る
int psgIsPlaying(void);

// 効果音。音の入っているトラックだけを、終わるまで曲から借りる。その間も、曲は裏で進む
void psgPlaySe(const unsigned char *data);	// 前の効果音は、途中でも切り替わる
void psgStopSe(void);
int psgIsPlayingSe(void);

// 画面に出すときなどに
int psgFrequency(int track);			// 鳴っている音の、周波数レジスタの値。鳴っていなければ 0、ノイズなら PSG_NOISE
int psgCount(int track);				// 音を出した回数。増えたら、新しい音
int psgIsLent(int track);				// 効果音に貸している途中なら 0 以外

#endif	// __PSG_PSG_H__
