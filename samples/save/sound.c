//--------------------------------------------------------------------------------------------------
// File		: sound.c
// Desc		: 効果音のラッパー。PSG の1チャンネルだけを使う
//			: 音は「高さを、何フレーム鳴らすか」の表で持って、1フレームに1つ進める
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/soundbox.h>
#include "sound.h"

#define	CHANNEL				(0)
#define	WAVE_SIZE			(32)
#define	VOLUME_MAX			(31)
#define	VOLUME_STEP			(2)			// 1フレームごとに、小さくする量

// 音の高さ。PSG は 3579545 ÷ (32 × 値) Hz
#define	NOTE(hz)			(3579545 / (32 * (hz)))

typedef struct _SOUNDSTEP {
	short	note;
	short	frames;			// 0 で終わり
} SOUNDSTEP;

static const SOUNDSTEP sFish[] = { { NOTE(784), 4 }, { NOTE(1175), 8 }, { 0, 0 } };
static const SOUNDSTEP sCursor[] = { { NOTE(880), 3 }, { 0, 0 } };
static const SOUNDSTEP sDecide[] = { { NOTE(988), 3 }, { NOTE(1319), 7 }, { 0, 0 } };
static const SOUNDSTEP sCancel[] = { { NOTE(659), 3 }, { NOTE(494), 7 }, { 0, 0 } };
static const SOUNDSTEP sError[] = { { NOTE(220), 6 }, { NOTE(196), 12 }, { 0, 0 } };
static const SOUNDSTEP sDone[] = { { NOTE(523), 5 }, { NOTE(659), 5 }, { NOTE(784), 5 }, { NOTE(1047), 12 }, { 0, 0 } };
static const SOUNDSTEP *const sSounds[] = { sFish, sCursor, sDecide, sCancel, sError, sDone };

static const SOUNDSTEP *sStep;			// 鳴らしているところ。0 なら、鳴っていない
static int sFrame;						// 今の高さになってからのフレーム数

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
	soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, CHANNEL);
	soundbox_write_psg_wave(wave);
	soundbox_write_reg(SOUNDBOX_PSG_VOLUME, SOUNDBOX_PSG_LR(12, 12));
	sStep = 0;
}
//--------------------------------------------------------------------------------------------------
// soundExit
// Desc		: 音を止める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundExit(void)
{
	sStep = 0;
	soundbox_write_reg(SOUNDBOX_PSG_CONTROL, 0);
}
//--------------------------------------------------------------------------------------------------
// soundPlay
// Desc		: 鳴らす。前の音は、途中でも切り替わる
// Param	: 音（SOUND_*）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundPlay(int no)
{
	sStep = sSounds[no];
	sFrame = 0;
}
//--------------------------------------------------------------------------------------------------
// soundUpdate
// Desc		: 音を進める。1フレームに1回呼ぶ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void soundUpdate(void)
{
	int volume;

	if (sStep == 0) {
		return;
	}
	if (sFrame == 0) {
		soundbox_write_reg(SOUNDBOX_PSG_FREQUENCY_L, sStep->note & 0xFF);
		soundbox_write_reg(SOUNDBOX_PSG_FREQUENCY_H, sStep->note >> 8);
	}
	volume = VOLUME_MAX - sFrame * VOLUME_STEP;
	soundbox_write_reg(SOUNDBOX_PSG_CONTROL, SOUNDBOX_PSG_ON | ((volume > 0) ? volume : 0));

	sFrame++;
	if (sFrame >= sStep->frames) {
		sFrame = 0;
		sStep++;
		if (sStep->frames == 0) {
			soundExit();
		}
	}
}
