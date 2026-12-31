//--------------------------------------------------------------------------------------------------
// File		: sound.c
// Desc		: 音のラッパー。PSG の6チャンネルを、役目ごとに分ける
//			: PSG はチャンネルを選んでから書くので、書くのは、割り込みで動く soundTick だけにする
//			: ほかの関数は、してほしいことを変数に置くだけ
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/soundbox.h>
#include "sound.h"

// チャンネル。雑音が出せるのは 4 と 5 だけ
#define	CH_WHISTLE			(0)			// 0、1、2 の和音
#define	WHISTLE_COUNT		(3)
#define	CH_MUSIC			(3)
#define	CH_CHUFF			(4)
#define	CH_BRAKE			(5)
#define	CH_COUNT			(6)

#define	WAVE_SIZE			(32)
#define	VOLUME_MAX			(31)
#define	CHUFF_STEP			(2)			// 1回ごとに、小さくする量
#define	CHUFF_PITCH			(22)		// 雑音の高さ
#define	BRAKE_PITCH			(3)
#define	WHISTLE_VOLUME		(26)
#define	WHISTLE_STEP		(3)			// 鳴り始めと終わりの、変わる速さ
#define	WHISTLE_BEND		(2)			// 鳴り始めは、少し低い
#define	MUSIC_STEP			(2)

// 音の高さ。PSG は 3579545 ÷ (32 × 値) Hz
#define	NOTE(hz)			(3579545 / (32 * (hz)))

typedef struct _SOUNDSTEP {
	short	note;
	short	ticks;			// 0 で終わり
} SOUNDSTEP;

static const short sWhistleNote[WHISTLE_COUNT] = { NOTE(349), NOTE(440), NOTE(523) };
static const SOUNDSTEP sStart[] = { { NOTE(523), 8 }, { NOTE(659), 8 }, { NOTE(784), 8 }, { NOTE(1047), 20 }, { 0, 0 } };
static const SOUNDSTEP sGood[] = { { NOTE(784), 6 }, { NOTE(988), 6 }, { NOTE(1175), 6 }, { NOTE(1568), 18 }, { 0, 0 } };
static const SOUNDSTEP sBad[] = { { NOTE(330), 10 }, { NOTE(262), 20 }, { 0, 0 } };
static const SOUNDSTEP sEnd[] = { { NOTE(659), 12 }, { NOTE(587), 12 }, { NOTE(523), 12 }, { NOTE(784), 12 }, { NOTE(1047), 30 }, { 0, 0 } };
static const SOUNDSTEP *const sMusics[] = { sStart, sGood, sBad, sEnd };

// してほしいこと
static const SOUNDSTEP *volatile sMusic;	// 鳴らしているところ。0 なら、鳴っていない
static volatile int sMusicTick;
static volatile int sChuff;					// 今の音量
static volatile int sBrake;
static volatile int sWhistle;				// 鳴らしたい音量

static int sWhistleNow;						// 今の音量

static void SetChannel(int channel, int volume);
static void SetNote(int note);

//--------------------------------------------------------------------------------------------------
// SetChannel
// Desc		: チャンネルを選んで、音量を決める
// Param	: チャンネル
//			: 音量（0〜31）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SetChannel(int channel, int volume)
{
	soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, channel);
	soundbox_write_reg(SOUNDBOX_PSG_CONTROL, (volume > 0) ? (SOUNDBOX_PSG_ON | volume) : 0);
}
//--------------------------------------------------------------------------------------------------
// SetNote
// Desc		: 選んでいるチャンネルの、音の高さを決める
// Param	: NOTE の値
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SetNote(int note)
{
	soundbox_write_reg(SOUNDBOX_PSG_FREQUENCY_L, note & 0xFF);
	soundbox_write_reg(SOUNDBOX_PSG_FREQUENCY_H, note >> 8);
}
//--------------------------------------------------------------------------------------------------
// soundInit
// Desc		: 使えるようにする。波形は、角を取った四角い波
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundInit(void)
{
	unsigned char wave[WAVE_SIZE];
	int i;

	for (i = 0; i < WAVE_SIZE; i++) {
		wave[i] = (i < WAVE_SIZE / 2) ? 24 : 7;
	}
	wave[0] = 16;
	wave[WAVE_SIZE / 2] = 16;

	soundbox_write_reg(SOUNDBOX_PSG_LFO_CONTROL, 0);
	soundbox_write_reg(SOUNDBOX_PSG_MAIN_VOLUME, SOUNDBOX_PSG_LR(15, 15));
	for (i = 0; i < CH_COUNT; i++) {
		soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, i);
		soundbox_write_psg_wave(wave);
		soundbox_write_reg(SOUNDBOX_PSG_VOLUME, SOUNDBOX_PSG_LR(12, 12));
	}
	soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, CH_CHUFF);
	soundbox_write_reg(SOUNDBOX_PSG_NOISE, SOUNDBOX_PSG_NOISE_ON | CHUFF_PITCH);
	soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, CH_BRAKE);
	soundbox_write_reg(SOUNDBOX_PSG_NOISE, SOUNDBOX_PSG_NOISE_ON | BRAKE_PITCH);

	sMusic = 0;
	sMusicTick = 0;
	sChuff = 0;
	sBrake = 0;
	sWhistle = 0;
	sWhistleNow = 0;
}
//--------------------------------------------------------------------------------------------------
// soundExit
// Desc		: 音を止める。割り込みを止めてから呼ぶこと
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundExit(void)
{
	int i;

	for (i = 0; i < CH_COUNT; i++) {
		SetChannel(i, 0);
	}
	for (i = CH_CHUFF; i <= CH_BRAKE; i++) {
		soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, i);
		soundbox_write_reg(SOUNDBOX_PSG_NOISE, 0);
	}
}
//--------------------------------------------------------------------------------------------------
// soundTick
// Desc		: 音を進める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundTick(void)
{
	const SOUNDSTEP *step;
	int i;

	// 汽笛。ゆっくり大きく、ゆっくり小さく
	if (sWhistleNow < sWhistle) {
		sWhistleNow += WHISTLE_STEP;
	}
	else if (sWhistleNow > sWhistle) {
		sWhistleNow -= WHISTLE_STEP;
	}
	for (i = 0; i < WHISTLE_COUNT; i++) {
		SetChannel(CH_WHISTLE + i, sWhistleNow);
		SetNote(sWhistleNote[i] + (WHISTLE_VOLUME - sWhistleNow) / WHISTLE_BEND);
	}

	// 煙突とブレーキの雑音
	SetChannel(CH_CHUFF, sChuff);
	if (sChuff > 0) {
		sChuff -= CHUFF_STEP;
	}
	SetChannel(CH_BRAKE, sBrake);

	// 短い曲
	step = sMusic;
	if (step != 0) {
		i = VOLUME_MAX - sMusicTick * MUSIC_STEP;
		SetChannel(CH_MUSIC, (i > 0) ? i : 0);
		SetNote(step->note);
		sMusicTick++;
		if (sMusicTick >= step->ticks) {
			sMusicTick = 0;
			step++;
			if (step->ticks == 0) {
				step = 0;
				SetChannel(CH_MUSIC, 0);
			}
			sMusic = step;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// soundPlay
// Desc		: 短い曲を鳴らす。前の曲は、途中でも切り替わる
// Param	: SOUND_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundPlay(int no)
{
	sMusic = 0;				// 途中で割り込まれても、前の曲が混ざらないようにする
	sMusicTick = 0;
	sMusic = sMusics[no];
}
//--------------------------------------------------------------------------------------------------
// soundChuff
// Desc		: 煙突の「シュッ」を1回鳴らす
// Param	: 音量（0〜31）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundChuff(int volume)
{
	sChuff = volume;
}
//--------------------------------------------------------------------------------------------------
// soundWhistle
// Desc		: 汽笛を鳴らす、止める
// Param	: 鳴らす
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundWhistle(int isOn)
{
	sWhistle = isOn ? (WHISTLE_VOLUME / WHISTLE_STEP * WHISTLE_STEP) : 0;
}
//--------------------------------------------------------------------------------------------------
// soundBrake
// Desc		: ブレーキのきしむ音
// Param	: 音量（0〜31）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundBrake(int volume)
{
	sBrake = volume;
}
