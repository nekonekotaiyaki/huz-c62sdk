//--------------------------------------------------------------------------------------------------
// File		: psg.c
// Desc		: .psg（huz-mml で作った曲と効果音）を鳴らすドライバ
//			: タイマーの割り込みごとに、トラックの命令を読んで、HuC6230 の PSG に書く。形は huz-mml の README
//			: 曲と効果音は、速さが違う。割り込みのたびに、過ぎた時間をそれぞれに足して、自分の間隔に届いたら1つ進める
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
#define	HEAD_USED			(10)		// 音の入っているトラックの印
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

// 命令 OP_REG の番号は、マニュアルの番号。SOUNDBOX_PSG_* は、その2倍
#define	REG(no)				((no) * 2)

#define	TONE_NOISE			(0xFF)
#define	NOISE_TRACK			(4)			// ノイズを出せるのは、ここから
#define	VOLUME_MAX			(31)
#define	MAIN_VOLUME			(12)
#define	PAN_CENTER			SOUNDBOX_PSG_LR(15, 15)
#define	SE_PERIOD			TIMER_MICROSECONDS(4000)	// 効果音の間の、割り込みの間隔。曲の音も、最大でこれだけ遅れる

#define	LOW_HIGH(p)			((p)[0] | ((p)[1] << 8))

typedef struct _TRACK {
	const unsigned char *top;
	const unsigned char *now;			// 次に読む命令。0 なら、終わっている
	int wait;							// 次に読むまでの回数
	int tone;
	int volume;
	int pan;
	int frequency;						// 鳴っている音。0 なら、鳴っていない。ノイズなら PSG_NOISE
	int noise;							// ノイズのレジスタの値
} TRACK;

typedef struct _PLAYER {
	TRACK tracks[PSG_TRACKS];
	const unsigned char *waves;
	int period;							// 1つ進めるまでの、タイマーの数
	int passed;							// 前に進めてから過ぎた、タイマーの数
	volatile int isPlaying;
} PLAYER;

static PLAYER sSong;
static PLAYER sSe;
static volatile int sLent;				// 効果音に貸しているトラックの印
static const unsigned char *sWaves[PSG_TRACKS];		// チャンネルに入っている波形。0 なら、分からない
static volatile int sCounts[PSG_TRACKS];
static int sPeriod;						// 今数えている間隔。0 なら、タイマーは止まっている
static int sNextPeriod;					// その次からの間隔
static int sIsChanged;					// 間隔を決め直す印

static int IsFree(const PLAYER *player, int no);
static void Sound(const PLAYER *player, int no);
static void Run(PLAYER *player, int no);
static void Tick(PLAYER *player);
static void Advance(PLAYER *player, int count);
static void Start(PLAYER *player, const unsigned char *data);
static void Stop(PLAYER *player);
static void ReturnTracks(void);
static void SetTimer(int period, int next);
static void CatchUp(void);
static void DecideTimer(void);
static void OnTimer(void);

//--------------------------------------------------------------------------------------------------
// IsFree
// Desc		: チャンネルに書いてよいか。曲は、貸しているトラックには書かない。効果音は、借りたトラックだけに書く
// Param	: 曲か効果音
//			: トラック番号
// Return	: 書いてよければ 0 以外
//--------------------------------------------------------------------------------------------------
static int IsFree(const PLAYER *player, int no)
{
	int isLent;

	isLent = (sLent >> no) & 1;
	return ((player == &sSe) ? isLent : !isLent);
}
//--------------------------------------------------------------------------------------------------
// Sound
// Desc		: 選んでいるチャンネルで、トラックの今の音を出す。波形は、違うものが入っているときだけ送る
// Param	: 曲か効果音
//			: トラック番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Sound(const PLAYER *player, int no)
{
	const TRACK *track;
	const unsigned char *wave;

	track = &player->tracks[no];
	if (track->frequency == PSG_NOISE) {
		sWaves[no] = 0;
		soundbox_write_reg(SOUNDBOX_PSG_NOISE, track->noise);
	}
	else {
		wave = player->waves + track->tone * WAVE_SIZE;
		if (sWaves[no] != wave) {
			sWaves[no] = wave;
			if (no >= NOISE_TRACK) {
				soundbox_write_reg(SOUNDBOX_PSG_NOISE, 0);
			}
			soundbox_write_psg_wave(wave);
		}
		soundbox_write_reg(SOUNDBOX_PSG_FREQUENCY_L, track->frequency & 0xFF);
		soundbox_write_reg(SOUNDBOX_PSG_FREQUENCY_H, track->frequency >> 8);
	}
	soundbox_write_reg(SOUNDBOX_PSG_CONTROL, SOUNDBOX_PSG_ON | track->volume);
}
//--------------------------------------------------------------------------------------------------
// Run
// Desc		: 1トラックの命令を、次に待つところまで読む
// Param	: 曲か効果音
//			: トラック番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Run(PLAYER *player, int no)
{
	TRACK *track;
	const unsigned char *p;
	int isFree;
	int op;

	track = &player->tracks[no];
	isFree = IsFree(player, no);
	soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, no);
	p = track->now;
	for (;;) {
		op = *p++;
		if (op < OP_WAIT) {
			track->wait = op;
			break;
		}
		if (((op & OP_ON_MASK) == OP_ON) || (op == OP_NOISE)) {
			if (op == OP_NOISE) {
				track->frequency = PSG_NOISE;
				track->noise = *p++;
			}
			else {
				track->frequency = ((op & ~OP_ON_MASK) << 8) | *p++;
			}
			if (isFree) {
				sCounts[no]++;
				Sound(player, no);
			}
		}
		else if (op == OP_OFF) {
			track->frequency = 0;
			if (isFree) {
				soundbox_write_reg(SOUNDBOX_PSG_CONTROL, 0);
			}
		}
		else if (op == OP_TONE) {
			track->tone = *p++;
		}
		else if (op == OP_VOLUME) {
			track->volume = *p++;
		}
		else if (op == OP_REG) {
			// 全体の音量は、曲のもの。効果音からは変えない
			if (REG(p[0]) == SOUNDBOX_PSG_MAIN_VOLUME) {
				if (player == &sSong) {
					soundbox_write_reg(SOUNDBOX_PSG_MAIN_VOLUME, p[1]);
				}
			}
			else {
				if (REG(p[0]) == SOUNDBOX_PSG_VOLUME) {
					track->pan = p[1];
				}
				if (isFree) {
					soundbox_write_reg(REG(p[0]), p[1]);
					soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, no);
				}
			}
			p += 2;
		}
		else if (op == OP_PERIOD) {
			if (player->period != LOW_HIGH(p)) {
				player->period = LOW_HIGH(p);
				sIsChanged = 1;
			}
			p += 2;
		}
		else if (op == OP_WAIT) {
			track->wait = LOW_HIGH(p);
			p += 2;
			break;
		}
		else if ((op == OP_LOOP) && (player == &sSong)) {
			p = track->top;
		}
		else {
			p = 0;						// 終わり。効果音は、くり返さない
			break;
		}
	}
	track->now = p;
}
//--------------------------------------------------------------------------------------------------
// Tick
// Desc		: 全部のトラックを、1つ進める
// Param	: 曲か効果音
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Tick(PLAYER *player)
{
	TRACK *track;
	int isPlaying;
	int i;

	isPlaying = 0;
	for (i = 0; i < PSG_TRACKS; i++) {
		track = &player->tracks[i];
		if (track->now == 0) {
			continue;
		}
		track->wait--;
		if (track->wait == 0) {
			Run(player, i);
		}
		isPlaying |= (track->now != 0);
	}
	if (!isPlaying) {
		player->isPlaying = 0;
		sIsChanged = 1;
	}
}
//--------------------------------------------------------------------------------------------------
// Advance
// Desc		: 過ぎた時間を足して、自分の間隔に届いた分だけ進める
// Param	: 曲か効果音
//			: 過ぎた時間（タイマーの数）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Advance(PLAYER *player, int count)
{
	player->passed += count;
	while (player->isPlaying && (player->passed >= player->period)) {
		player->passed -= player->period;
		Tick(player);
	}
}
//--------------------------------------------------------------------------------------------------
// Start
// Desc		: 先頭から始める。割り込みを禁止して呼ぶこと
// Param	: 曲か効果音
//			: .psg の中身
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Start(PLAYER *player, const unsigned char *data)
{
	const unsigned char *body;
	TRACK *track;
	int i;

	body = data + HEAD_SIZE;
	player->waves = body + PSG_TRACKS * 2;
	player->period = LOW_HIGH(data + HEAD_PERIOD);
	player->passed = 0;
	player->isPlaying = 1;
	for (i = 0; i < PSG_TRACKS; i++) {
		track = &player->tracks[i];
		track->top = body + LOW_HIGH(body + i * 2);
		track->now = track->top;
		track->tone = 0;
		track->volume = VOLUME_MAX;
		track->pan = PAN_CENTER;
		track->frequency = 0;
		if (IsFree(player, i)) {
			sWaves[i] = 0;
			soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, i);
			soundbox_write_reg(SOUNDBOX_PSG_CONTROL, 0);
			soundbox_write_reg(SOUNDBOX_PSG_VOLUME, PAN_CENTER);
			if (i >= NOISE_TRACK) {
				soundbox_write_reg(SOUNDBOX_PSG_NOISE, 0);
			}
		}
	}
	for (i = 0; i < PSG_TRACKS; i++) {
		Run(player, i);
	}
}
//--------------------------------------------------------------------------------------------------
// Stop
// Desc		: 止める。割り込みを禁止して呼ぶこと
// Param	: 曲か効果音
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Stop(PLAYER *player)
{
	int i;

	player->isPlaying = 0;
	for (i = 0; i < PSG_TRACKS; i++) {
		player->tracks[i].now = 0;
		player->tracks[i].frequency = 0;
		if (IsFree(player, i)) {
			soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, i);
			soundbox_write_reg(SOUNDBOX_PSG_CONTROL, 0);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// ReturnTracks
// Desc		: 借りたトラックを、曲に返す。曲の音が裏で続いていたら、そこから鳴らす
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ReturnTracks(void)
{
	int lent;
	int i;

	Stop(&sSe);
	lent = sLent;
	sLent = 0;
	for (i = 0; i < PSG_TRACKS; i++) {
		if (((lent >> i) & 1) == 0) {
			continue;
		}
		soundbox_write_reg(SOUNDBOX_PSG_CHANNEL, i);
		soundbox_write_reg(SOUNDBOX_PSG_VOLUME, sSong.tracks[i].pan);
		if (sSong.tracks[i].frequency != 0) {
			Sound(&sSong, i);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// SetTimer
// Desc		: 割り込みの間隔を決めて、今から数え直す。TIMER_PERIOD は、数え始めるときに読まれるので、すぐ後に書けば、次の回の間隔になる
// Param	: 最初の間隔
//			: その次からの間隔
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SetTimer(int period, int next)
{
	sPeriod = (period > 0) ? period : 1;
	sNextPeriod = next;
	timer_write_reg(TIMER_CONTROL, 0);
	timer_write_reg(TIMER_PERIOD, sPeriod);
	timer_write_reg(TIMER_CONTROL, TIMER_RUN | TIMER_IRQ_ENABLE);
	timer_write_reg(TIMER_PERIOD, next);
}
//--------------------------------------------------------------------------------------------------
// CatchUp
// Desc		: 割り込みを待たずに、今までに過ぎた時間を足す。タイマーを数え直す前に呼ぶ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void CatchUp(void)
{
	int count;
	int isDone;

	if (sPeriod == 0) {
		return;
	}
	// 2つのレジスタを読む間に、ちょうど数え終わることがある
	do {
		isDone = timer_read_reg(TIMER_CONTROL) & TIMER_DONE;
		count = timer_read_reg(TIMER_COUNT);
	} while (isDone != (timer_read_reg(TIMER_CONTROL) & TIMER_DONE));

	count = isDone ? (sPeriod + sNextPeriod - count) : (sPeriod - count);
	sSong.passed += count;
	sSe.passed += count;
}
//--------------------------------------------------------------------------------------------------
// DecideTimer
// Desc		: 割り込みの間隔を決め直す。曲だけなら、曲の間隔。効果音の間は、両方に合うように細かくする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DecideTimer(void)
{
	int period;

	sIsChanged = 0;
	if (sSe.isPlaying) {
		period = (sSe.period < SE_PERIOD) ? sSe.period : SE_PERIOD;
		if ((sPeriod != period) || (sNextPeriod != period)) {
			SetTimer(period, period);
		}
	}
	else if (sSong.isPlaying) {
		SetTimer(sSong.period - sSong.passed, sSong.period);
	}
	else {
		sPeriod = 0;
		timer_write_reg(TIMER_CONTROL, 0);
	}
}
//--------------------------------------------------------------------------------------------------
// OnTimer
// Desc		: タイマーの割り込み。曲と効果音を進める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void interrupt OnTimer(void)
{
	int count;

	IRQ_SAVE;

	timer_write_reg(TIMER_CONTROL, TIMER_RUN | TIMER_IRQ_ENABLE);		// 終わった印を消す
	count = sPeriod;
	sPeriod = sNextPeriod;
	Advance(&sSong, count);
	Advance(&sSe, count);
	if (sIsChanged) {
		if ((sLent != 0) && !sSe.isPlaying) {
			ReturnTracks();
		}
		DecideTimer();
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
	sLent = 0;
	sPeriod = 0;
	timer_write_reg(TIMER_CONTROL, 0);
	Stop(&sSong);
	sSe.isPlaying = 0;
	soundbox_write_reg(SOUNDBOX_PSG_LFO_CONTROL, 0);
	soundbox_write_reg(SOUNDBOX_PSG_MAIN_VOLUME, SOUNDBOX_PSG_LR(MAIN_VOLUME, MAIN_VOLUME));
	irq_set_handler(IRQ_LEVEL_TIMER, OnTimer);
	irq_write_reg(IRQ_MASK, irq_read_reg(IRQ_MASK) & ~IRQ_TIMER);
}
//--------------------------------------------------------------------------------------------------
// psgExit
// Desc		: 曲も効果音も止めて、タイマーを返す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void psgExit(void)
{
	psgStop();
	psgStopSe();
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
	unsigned int psw;

	if ((data[HEAD_TYPE] != TYPE_PSG) || (data[HEAD_TRACKS] != PSG_TRACKS)) {
		return;
	}
	psw = irq_disable();
	CatchUp();
	soundbox_write_reg(SOUNDBOX_PSG_LFO_CONTROL, 0);
	soundbox_write_reg(SOUNDBOX_PSG_MAIN_VOLUME, SOUNDBOX_PSG_LR(MAIN_VOLUME, MAIN_VOLUME));
	Start(&sSong, data);
	sPeriod = 0;
	DecideTimer();
	irq_restore(psw);
}
//--------------------------------------------------------------------------------------------------
// psgStop
// Desc		: 曲を止める。効果音は、最後まで鳴る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void psgStop(void)
{
	unsigned int psw;

	psw = irq_disable();
	Stop(&sSong);
	if (!sSe.isPlaying) {
		DecideTimer();
	}
	irq_restore(psw);
}
//--------------------------------------------------------------------------------------------------
// psgIsPlaying
// Desc		: 曲を鳴らしている途中か
// Param	: なし
// Return	: 途中なら 0 以外。くり返す曲は、止めるまでずっと
//--------------------------------------------------------------------------------------------------
int psgIsPlaying(void)
{
	return (sSong.isPlaying);
}
//--------------------------------------------------------------------------------------------------
// psgPlaySe
// Desc		: 効果音を鳴らす。音の入っているトラックだけを、終わるまで曲から借りる
// Param	: .psg の中身。種類が違えば、何もしない
// Return	: なし
//--------------------------------------------------------------------------------------------------
void psgPlaySe(const unsigned char *data)
{
	unsigned int psw;

	if ((data[HEAD_TYPE] != TYPE_PSG) || (data[HEAD_TRACKS] != PSG_TRACKS)) {
		return;
	}
	psw = irq_disable();
	CatchUp();
	// 前の効果音だけが使っていたトラックは、先に返す
	if (sLent != 0) {
		ReturnTracks();
	}
	sLent = data[HEAD_USED];
	Start(&sSe, data);
	sPeriod = 0;
	DecideTimer();
	irq_restore(psw);
}
//--------------------------------------------------------------------------------------------------
// psgStopSe
// Desc		: 効果音を止めて、トラックを曲に返す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void psgStopSe(void)
{
	unsigned int psw;

	psw = irq_disable();
	if (sSe.isPlaying) {
		CatchUp();
		ReturnTracks();
		DecideTimer();
	}
	irq_restore(psw);
}
//--------------------------------------------------------------------------------------------------
// psgIsPlayingSe
// Desc		: 効果音を鳴らしている途中か
// Param	: なし
// Return	: 途中なら 0 以外
//--------------------------------------------------------------------------------------------------
int psgIsPlayingSe(void)
{
	return (sSe.isPlaying);
}
//--------------------------------------------------------------------------------------------------
// psgFrequency
// Desc		: 鳴っている音の高さ。貸しているトラックでは、効果音の方
// Param	: トラック番号
// Return	: 周波数レジスタの値。鳴っていなければ 0、ノイズなら PSG_NOISE
//--------------------------------------------------------------------------------------------------
int psgFrequency(int track)
{
	return (psgIsLent(track) ? sSe.tracks[track].frequency : sSong.tracks[track].frequency);
}
//--------------------------------------------------------------------------------------------------
// psgCount
// Desc		: 音を出した回数。増えたら、新しい音
// Param	: トラック番号
// Return	: 回数
//--------------------------------------------------------------------------------------------------
int psgCount(int track)
{
	return (sCounts[track]);
}
//--------------------------------------------------------------------------------------------------
// psgIsLent
// Desc		: 効果音に貸している途中か
// Param	: トラック番号
// Return	: 貸していれば 0 以外
//--------------------------------------------------------------------------------------------------
int psgIsLent(int track)
{
	return ((sLent >> track) & 1);
}
