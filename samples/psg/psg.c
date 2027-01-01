//--------------------------------------------------------------------------------------------------
// File		: psg.c
// Desc		: .psg（huz-mml で作った曲）を鳴らすドライバ
//			: タイマーの割り込みごとに、6トラックの命令を読んで、HuC6230 の PSG に書く。形は README.md
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include <huz/soundbox.h>
#include <huz/timer.h>
#include "psg.h"

// ファイルの見出し
#define	TYPE_PSG			(26)
#define	HEAD_TYPE			(0)
#define	HEAD_TRACKS			(4)
#define	HEAD_PERIOD			(8)
#define	HEAD_SIZE			(16)
#define	WAVE_SIZE			(32)

// 命令。0x01〜0x7F は、その回数だけ待つ
#define	OP_WAIT				(0x80)		// 下、上: 127 回より長く待つ
#define	OP_ON				(0x90)		// 下: 音を出す。命令の下の4ビットは、周波数の上の4ビット
#define	OP_ON_MASK			(0xF0)
#define	OP_OFF				(0xA0)		// 音を止める
#define	OP_NOISE			(0xA1)		// 値: ノイズを出す
#define	OP_TONE				(0xB0)		// 番号: 音色を変える
#define	OP_VOLUME			(0xC0)		// 音量: 次の音から変わる
#define	OP_REG				(0xD0)		// 番号、値: レジスタに書く
#define	OP_PERIOD			(0xE0)		// 下、上: テンポを変える
#define	OP_LOOP				(0xF0)		// 先頭に戻る
#define	OP_END				(0xFF)

#define	TONE_NONE			(-1)
#define	TONE_NOISE			(0xFF)
#define	NOISE_TRACK			(4)			// ノイズを出せるのは、ここから

#define	VOLUME_MAX			(31)
#define	MAIN_VOLUME			(12)
#define	LOW_HIGH(p)			((p)[0] | ((p)[1] << 8))

typedef struct _TRACK {
	const unsigned char *top;
	const unsigned char *now;			// 次に読む命令。0 なら、終わっている
	int wait;							// 次に読むまでの、割り込みの回数
	int tone;							// 今チャンネルに入っている音色
	int volume;
	int frequency;
	int count;
} TRACK;

static TRACK sTracks[PSG_TRACKS];
static const unsigned char *sWaves;
static volatile int sIsPlaying;

static void SetPeriod(int period);
static void SetTone(TRACK *track, int no, int tone);
static void Run(TRACK *track, int no);
static void Silence(void);
static void OnTimer(void);

//--------------------------------------------------------------------------------------------------
// SetPeriod
// Desc		: 割り込みの間隔を決めて、今から数え直す。数えている途中で TIMER_PERIOD を書いても、次の回からしか変わらないので、一度止める
// Param	: TIMER_PERIOD の値
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SetPeriod(int period)
{
	timer_write_reg(TIMER_CONTROL, 0);
	timer_write_reg(TIMER_PERIOD, period);
	timer_write_reg(TIMER_CONTROL, TIMER_RUN | TIMER_IRQ_ENABLE);
}
//--------------------------------------------------------------------------------------------------
// SetTone
// Desc		: 選んでいるチャンネルに、音色を入れる。同じものが入っていれば、何もしない
// Param	: トラック
//			: トラック番号
//			: 音色の番号（TONE_NOISE なら、波形は要らない）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SetTone(TRACK *track, int no, int tone)
{
	if (track->tone == tone) {
		return;
	}
	track->tone = tone;
	if (tone == TONE_NOISE) {
		return;
	}
	if (no >= NOISE_TRACK) {
		soundbox_write_reg(SOUNDBOX_PSG_NOISE, 0);
	}
	soundbox_write_psg_wave(sWaves + tone * WAVE_SIZE);
}
//--------------------------------------------------------------------------------------------------
// Run
// Desc		: 1トラックの命令を、次に待つところまで読む
// Param	: トラック
//			: トラック番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Run(TRACK *track, int no)
{
	const unsigned char *p;
	int op;

	soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, no);
	p = track->now;
	for (;;) {
		op = *p++;
		if (op < OP_WAIT) {
			track->wait = op;
			break;
		}
		if ((op & OP_ON_MASK) == OP_ON) {
			track->frequency = ((op & ~OP_ON_MASK) << 8) | *p++;
			track->count++;
			soundbox_write_reg(SOUNDBOX_PSG_FREQUENCY_L, track->frequency & 0xFF);
			soundbox_write_reg(SOUNDBOX_PSG_FREQUENCY_H, track->frequency >> 8);
			soundbox_write_reg(SOUNDBOX_PSG_CONTROL, SOUNDBOX_PSG_ON | track->volume);
			continue;
		}
		if (op == OP_OFF) {
			track->frequency = 0;
			soundbox_write_reg(SOUNDBOX_PSG_CONTROL, 0);
		}
		else if (op == OP_NOISE) {
			track->frequency = PSG_NOISE;
			track->count++;
			soundbox_write_reg(SOUNDBOX_PSG_NOISE, *p++);
			soundbox_write_reg(SOUNDBOX_PSG_CONTROL, SOUNDBOX_PSG_ON | track->volume);
		}
		else if (op == OP_TONE) {
			SetTone(track, no, *p++);
		}
		else if (op == OP_VOLUME) {
			track->volume = *p++;
		}
		else if (op == OP_REG) {
			soundbox_write_reg(p[0] * 2, p[1]);		// SOUNDBOX_PSG_* は、マニュアルの番号の2倍
			soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, no);
			p += 2;
		}
		else if (op == OP_PERIOD) {
			SetPeriod(LOW_HIGH(p));
			p += 2;
		}
		else if (op == OP_WAIT) {
			track->wait = LOW_HIGH(p);
			p += 2;
			break;
		}
		else if (op == OP_LOOP) {
			p = track->top;
		}
		else {
			p = 0;
			break;
		}
	}
	track->now = p;
}
//--------------------------------------------------------------------------------------------------
// Silence
// Desc		: 全部のチャンネルを止める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Silence(void)
{
	int i;

	for (i = 0; i < PSG_TRACKS; i++) {
		sTracks[i].now = 0;
		sTracks[i].frequency = 0;
		soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, i);
		soundbox_write_reg(SOUNDBOX_PSG_CONTROL, 0);
	}
}
//--------------------------------------------------------------------------------------------------
// OnTimer
// Desc		: タイマーの割り込み。曲を1つ進める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void interrupt OnTimer(void)
{
	TRACK *track;
	int isPlaying;
	int i;

	IRQ_SAVE;

	timer_write_reg(TIMER_CONTROL, TIMER_RUN | TIMER_IRQ_ENABLE);		// 終わった印を消す
	isPlaying = 0;
	for (i = 0; i < PSG_TRACKS; i++) {
		track = &sTracks[i];
		if (track->now == 0) {
			continue;
		}
		track->wait--;
		if (track->wait == 0) {
			Run(track, i);
		}
		isPlaying |= (track->now != 0);
	}
	if (!isPlaying) {
		timer_write_reg(TIMER_CONTROL, 0);
		sIsPlaying = 0;
	}
}
//--------------------------------------------------------------------------------------------------
// psgInit
// Desc		: 使えるようにする。タイマーと、PSG の全部のチャンネルを使う
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void psgInit(void)
{
	sIsPlaying = 0;
	timer_write_reg(TIMER_CONTROL, 0);
	Silence();
	irq_set_handler(IRQ_LEVEL_TIMER, OnTimer);
	irq_write_reg(IRQ_MASK, irq_read_reg(IRQ_MASK) & ~IRQ_TIMER);
}
//--------------------------------------------------------------------------------------------------
// psgExit
// Desc		: 止めて、タイマーを返す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void psgExit(void)
{
	psgStop();
	irq_write_reg(IRQ_MASK, irq_read_reg(IRQ_MASK) | IRQ_TIMER);
}
//--------------------------------------------------------------------------------------------------
// psgPlay
// Desc		: 曲を始める。鳴っている曲は、途中でも切り替わる
// Param	: .psg の中身。種類が違えば、何もしない
// Return	: なし
//--------------------------------------------------------------------------------------------------
void psgPlay(const unsigned char *data)
{
	const unsigned char *body;
	TRACK *track;
	unsigned int psw;
	int i;

	if ((data[HEAD_TYPE] != TYPE_PSG) || (data[HEAD_TRACKS] != PSG_TRACKS)) {
		return;
	}
	psw = irq_disable();
	Silence();
	soundbox_write_reg(SOUNDBOX_PSG_LFO_CONTROL, 0);
	soundbox_write_reg(SOUNDBOX_PSG_MAIN_VOLUME, SOUNDBOX_PSG_LR(MAIN_VOLUME, MAIN_VOLUME));

	body = data + HEAD_SIZE;
	sWaves = body + PSG_TRACKS * 2;
	for (i = 0; i < PSG_TRACKS; i++) {
		track = &sTracks[i];
		track->top = body + LOW_HIGH(body + i * 2);
		track->now = track->top;
		track->tone = TONE_NONE;
		track->volume = VOLUME_MAX;
		track->count = 0;
		soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, i);
		soundbox_write_reg(SOUNDBOX_PSG_VOLUME, SOUNDBOX_PSG_LR(15, 15));
		if (i >= NOISE_TRACK) {
			soundbox_write_reg(SOUNDBOX_PSG_NOISE, 0);
		}
	}
	SetPeriod(LOW_HIGH(data + HEAD_PERIOD));
	for (i = 0; i < PSG_TRACKS; i++) {
		Run(&sTracks[i], i);
	}
	sIsPlaying = 1;
	irq_restore(psw);
}
//--------------------------------------------------------------------------------------------------
// psgStop
// Desc		: 曲を止める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void psgStop(void)
{
	unsigned int psw;

	psw = irq_disable();
	timer_write_reg(TIMER_CONTROL, 0);
	Silence();
	sIsPlaying = 0;
	irq_restore(psw);
}
//--------------------------------------------------------------------------------------------------
// psgIsPlaying
// Desc		: 鳴らしている途中か
// Param	: なし
// Return	: 途中なら 0 以外。くり返す曲は、止めるまでずっと
//--------------------------------------------------------------------------------------------------
int psgIsPlaying(void)
{
	return (sIsPlaying);
}
//--------------------------------------------------------------------------------------------------
// psgFrequency
// Desc		: 鳴っている音の高さ
// Param	: トラック番号
// Return	: 周波数レジスタの値。鳴っていなければ 0、ノイズなら PSG_NOISE
//--------------------------------------------------------------------------------------------------
int psgFrequency(int track)
{
	return (sTracks[track].frequency);
}
//--------------------------------------------------------------------------------------------------
// psgCount
// Desc		: 曲を始めてから、音を出した回数
// Param	: トラック番号
// Return	: 回数
//--------------------------------------------------------------------------------------------------
int psgCount(int track)
{
	return (sTracks[track].count);
}
