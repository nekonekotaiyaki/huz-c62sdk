//--------------------------------------------------------------------------------------------------
// File		: movie.c
// Desc		: .mix を、CD から読みながら再生する
//			:
//			: CD → KRAM（ページ1 の 256KB を、輪のように使う）→ HuC6271（動画）
//			:                                                 └ CPU → KRAM（ページ0 の小さい輪）→ HuC6230（音）
//			:
//			: - CD からは、32KB ずつ、DMA で KRAM に入れる。輪に 32KB の空きができたら、次を頼む。CPU は、頼むのと、終わりを調べるだけ
//			: - 動画は、コマの先頭のアドレスを、HuC6272 に教えるだけ。コマが輪の端をまたいでも、そのまま送られる
//			: - 音は、輪の中で、動画のコマの間に、とびとびに入っている。続けて並べないと鳴らせないので、CPU で別の輪に写す
//			: - 時間は、画面の数（1/60 秒）で数える。音のデータは、画面の速さにぴったり合うように、movieconv が作っている
//			:
//			: .mix の中身: ヘッダー（2048 バイト単位）のあとに、データが1列に並ぶ。1コマごとに、動画、音（左）、音（右）の順
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>
#include <huz/rainbow.h>
#include <huz/soundbox.h>
#include "cd.h"
#include "movie.h"

// .mix の先頭
typedef struct _MIXHEAD {
	unsigned int	magic;
	char			label[32];
	unsigned char	type;				// 0 なら、DCT の動画
	unsigned char	blocks;				// 16ラスターのブロックの数
	unsigned char	frameRate;
	unsigned char	audio;				// 下位4ビットが速さ、最上位がステレオ
	unsigned int	headSectors;
	unsigned int	dataSectors;
	unsigned int	fileSize;
} MIXHEAD;
#define	MIX_MAGIC			(0x0058494D)
#define	MIX_AUDIO_RATE(audio)	((audio) & 0x0F)	// 1〜4 が、4、8、16、32kHz
#define	MIX_AUDIO_STEREO	(0x80)

// そのあとに並ぶ、データの種類と大きさ
typedef struct _MIXITEM {
	unsigned short	size;
	unsigned short	type;
} MIXITEM;
#define	ITEM_LEFT			(1)
#define	ITEM_RIGHT			(2)
#define	ITEM_VIDEO			(3)
#define	ITEM_END			(5)

#define	HEAD_SECTORS_MAX	(8)
#define	FRAME_MAX			(1024)
#define	CHANNEL_COUNT		(2)

// コマごとの、データの位置（データの先頭からのバイト数）
typedef struct _FRAME {
	int				video;
	int				videoSize;
	int				audio[CHANNEL_COUNT];
	int				audioSize;
} FRAME;

// 動画の輪。KRAM のページ1 の、前半分
#define	RING_PAGE			(1)
#define	RING_SIZE			(0x40000)				// バイト。アドレスは、この大きさ（1バンク）で、自動で先頭に戻る
#define	RING_ADDRESS(offset)	(((offset) & (RING_SIZE - 1)) >> 1)
#define	CHUNK_SECTORS		(16)					// 1回に頼む量
#define	CHUNK_SIZE			(CHUNK_SECTORS * CD_SECTOR_SIZE)
#define	RETRY				(5)						// 読めないときに、やり直す回数

// 音の輪。KRAM のページ0。チャンネルごとに1つ
#define	AUDIO_WORDS			(0x2000)				// 16KB。16kHz で約2秒
#define	AUDIO_ADDRESS(channel)	((channel) * AUDIO_WORDS)
#define	AUDIO_VOLUME		(56)					// 0〜63

#define	KR_TOP				(8)						// 画面の一番上から出す、転送を始めるラスター
#define	VSYNC_RATE			(60)

static union {
	MIXHEAD			mix;
	unsigned char	bytes[HEAD_SECTORS_MAX * CD_SECTOR_SIZE];
} sHead;
static FRAME sFrame[FRAME_MAX];
static int sFrameCount;
static int sSector;						// .mix の位置
static int sChannels;					// 音のチャンネルの数。0 なら、音がない
static int sInterval;					// 1コマを出す長さ（1/60 秒単位）
static int sAhead;						// 音を、何コマ先まで写しておくか

static int sReceived;					// KRAM に入ったデータの終わり
static int sRequested;					// CD に頼んだデータの終わり
static int sShown;						// 出しているコマ
static int sAudioNext;					// 次に音を写すコマ
static int sAudioWrite;					// 音の輪に書いたワード数
static int sTime;						// 始めてからの時間（1/60 秒単位）
static int sLate;
static int sFailed;						// 続けて読めなかった回数

static void StopChips(void);
static int UsedOffset(void);
static int UpdateCd(void);
static int IsReceived(int end);
static void CopyAudio(int channel, int offset, int size);
static void UpdateAudio(int frame);

//--------------------------------------------------------------------------------------------------
// StopChips
// Desc		: 動画と音を止める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void StopChips(void)
{
	king_write_reg(KING_KR_CONTROL, 0);
	king_write_reg(KING_KS_CONTROL, 0);
	rainbow_write_reg(RAINBOW_CONTROL, 0);
	soundbox_write_reg(SOUNDBOX_ADPCM_CONTROL, SOUNDBOX_ADPCM_RESET0 | SOUNDBOX_ADPCM_RESET1);
}
//--------------------------------------------------------------------------------------------------
// UsedOffset
// Desc		: もう使わないデータの終わり。ここより前は、上書きしてよい
// Param	: なし
// Return	: データの先頭からのバイト数
//--------------------------------------------------------------------------------------------------
static int UsedOffset(void)
{
	int used;

	used = sFrame[sShown].video;			// 出しているコマは、毎フレーム、KRAM から送られている
	if ((sChannels > 0) && (sAudioNext < sFrameCount) && (sFrame[sAudioNext].audio[0] < used)) {
		used = sFrame[sAudioNext].audio[0];
	}
	return (used);
}
//--------------------------------------------------------------------------------------------------
// UpdateCd
// Desc		: 読み終わっていたら、次を頼む
// Param	: なし
// Return	: MOVIE_PLAYING、何度やっても読めなければ MOVIE_ERROR
//--------------------------------------------------------------------------------------------------
static int UpdateCd(void)
{
	int total;

	if (sReceived < sRequested) {
		switch (cdPoll()) {
		case CD_BUSY:
			return (MOVIE_PLAYING);
		case CD_OK:
			sReceived = sRequested;
			sFailed = 0;
			break;
		default:
			sRequested = sReceived;			// 読めなかったので、同じところをもう一度
			sFailed++;
			if (sFailed >= RETRY) {
				return (MOVIE_ERROR);
			}
			break;
		}
	}

	total = (int)sHead.mix.dataSectors * CD_SECTOR_SIZE;
	if ((sRequested < total) && (sRequested + CHUNK_SIZE - UsedOffset() <= RING_SIZE)) {
		int count;

		count = (total - sRequested) / CD_SECTOR_SIZE;
		count = (count < CHUNK_SECTORS) ? count : CHUNK_SECTORS;
		if (cdStartKram(sSector + (int)sHead.mix.headSectors + sRequested / CD_SECTOR_SIZE, RING_ADDRESS(sRequested), count) != CD_OK) {
			return (MOVIE_ERROR);
		}
		sRequested += count * CD_SECTOR_SIZE;
	}
	return (MOVIE_PLAYING);
}
//--------------------------------------------------------------------------------------------------
// IsReceived
// Desc		: そこまでのデータが、KRAM に入ったか
// Param	: データの先頭からのバイト数
// Return	: 入っていれば 0 以外
//--------------------------------------------------------------------------------------------------
static int IsReceived(int end)
{
	return (end <= sReceived);
}
//--------------------------------------------------------------------------------------------------
// CopyAudio
// Desc		: 音を、動画の輪から、音の輪へ写す。チャンネルごとの輪の端は、自分で戻す
// Param	: チャンネル
//			: データの位置
//			: バイト数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void CopyAudio(int channel, int offset, int size)
{
	static unsigned short buffer[256];
	int to;
	int words;

	to = sAudioWrite;
	size >>= 1;
	while (size > 0) {
		words = (size < 256) ? size : 256;
		if (words > AUDIO_WORDS - (to & (AUDIO_WORDS - 1))) {
			words = AUDIO_WORDS - (to & (AUDIO_WORDS - 1));
		}
		king_read_kram(KING_KRAM_ADDRESS(RING_PAGE, RING_ADDRESS(offset), 1), buffer, words);
		king_write_kram(KING_KRAM_ADDRESS(0, AUDIO_ADDRESS(channel) + (to & (AUDIO_WORDS - 1)), 1), buffer, words);
		offset += words * 2;
		to += words;
		size -= words;
	}
}
//--------------------------------------------------------------------------------------------------
// UpdateAudio
// Desc		: 来ている音を、少し先のコマの分まで写す
// Param	: 今のコマ
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void UpdateAudio(int frame)
{
	const FRAME *p;
	int i;

	while ((sAudioNext < sFrameCount) && (sAudioNext < frame + sAhead)) {
		p = &sFrame[sAudioNext];
		if (!IsReceived(p->audio[sChannels - 1] + p->audioSize)) {
			break;
		}
		for (i = 0; i < sChannels; i++) {
			CopyAudio(i, p->audio[i], p->audioSize);
		}
		sAudioWrite += p->audioSize / 2;
		sAudioNext++;
	}
}
//--------------------------------------------------------------------------------------------------
// movieOpen
// Desc		: 開く。先頭を読んで、コマごとの位置の表を作る
// Param	: CD の中の位置（セクター）
// Return	: 0=成功、MOVIE_ERROR=読めない、扱えない形
//--------------------------------------------------------------------------------------------------
int movieOpen(int sector)
{
	const MIXITEM *item;
	FRAME *frame;
	int offset;
	int i;

	sSector = sector;
	if (cdRead(sector, sHead.bytes, 1) != CD_OK) {
		return (MOVIE_ERROR);
	}
	if ((sHead.mix.magic != MIX_MAGIC) || (sHead.mix.type != 0) || (sHead.mix.headSectors > HEAD_SECTORS_MAX)) {
		return (MOVIE_ERROR);
	}
	if (cdRead(sector, sHead.bytes, (int)sHead.mix.headSectors) != CD_OK) {
		return (MOVIE_ERROR);
	}

	sFrameCount = 0;
	offset = 0;
	for (item = (const MIXITEM *)(&sHead.mix + 1); item->type != ITEM_END; item++) {
		frame = &sFrame[sFrameCount - 1];
		if (item->type == ITEM_VIDEO) {
			if (sFrameCount >= FRAME_MAX) {
				return (MOVIE_ERROR);
			}
			frame++;
			sFrameCount++;
			frame->video = offset;
			frame->videoSize = item->size;
			frame->audioSize = 0;
		}
		else if ((item->type == ITEM_LEFT) || (item->type == ITEM_RIGHT)) {
			frame->audio[item->type - ITEM_LEFT] = offset;
			frame->audioSize = item->size;
		}
		offset += item->size;
	}
	if (sFrameCount == 0) {
		return (MOVIE_ERROR);
	}

	sInterval = VSYNC_RATE / sHead.mix.frameRate;
	sChannels = (MIX_AUDIO_RATE(sHead.mix.audio) == 0) ? 0 : (((sHead.mix.audio & MIX_AUDIO_STEREO) != 0) ? 2 : 1);

	// 音の輪の、半分まで先に写す。多すぎると、まだ鳴っていないところを上書きする
	sAhead = 0;
	offset = 0;
	for (i = 0; (i < sFrameCount) && (offset < AUDIO_WORDS); i++) {
		offset += sFrame[i].audioSize;
		sAhead++;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// movieLoad
// Desc		: 最初から再生できるように、輪がいっぱいになるまで読む
// Param	: なし
// Return	: 0=成功、MOVIE_ERROR=読めない
//--------------------------------------------------------------------------------------------------
int movieLoad(void)
{
	sReceived = 0;
	sRequested = 0;
	sShown = 0;
	sAudioNext = 0;
	sAudioWrite = 0;
	sTime = 0;
	sLate = 0;
	sFailed = 0;
	StopChips();
	king_write_reg(KING_KRAM_PAGE, KING_PAGE_SCSI | KING_PAGE_KR);		// CD と動画がページ1、音はページ0

	// これ以上は頼めなくなるまで、ためる
	do {
		if (UpdateCd() != MOVIE_PLAYING) {
			return (MOVIE_ERROR);
		}
	} while (sReceived < sRequested);
	if (sChannels > 0) {
		UpdateAudio(0);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// movieStart
// Desc		: 始める。動画と音を、同時に動かす
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void movieStart(void)
{
	// .mix の速さの番号（1〜4）から、2つのチップの設定へ
	static const unsigned short kingRate[] = { 0, KING_KS_4KHZ, KING_KS_8KHZ, KING_KS_16KHZ, KING_KS_32KHZ };
	static const unsigned char soundRate[] = { 0, SOUNDBOX_ADPCM_4KHZ, SOUNDBOX_ADPCM_8KHZ, SOUNDBOX_ADPCM_16KHZ, SOUNDBOX_ADPCM_32KHZ };
	int rate;
	int i;

	if (sChannels > 0) {
		rate = MIX_AUDIO_RATE(sHead.mix.audio);
		for (i = 0; i < CHANNEL_COUNT; i++) {
			king_write_reg((i == 0) ? KING_KS_START0 : KING_KS_START1, AUDIO_ADDRESS(i) >> 8);
			king_write_reg32((i == 0) ? KING_KS_END0 : KING_KS_END1, AUDIO_ADDRESS(i) + AUDIO_WORDS - 1);
			king_write_reg((i == 0) ? KING_KS_BUFFER0 : KING_KS_BUFFER1, KING_KS_RING);
		}
		// モノラルなら、チャンネル0 を左右から出す。ステレオなら、0 が左、1 が右
		soundbox_write_reg(SOUNDBOX_ADPCM_VOLUME_L0, AUDIO_VOLUME);
		soundbox_write_reg(SOUNDBOX_ADPCM_VOLUME_R0, (sChannels == 1) ? AUDIO_VOLUME : 0);
		soundbox_write_reg(SOUNDBOX_ADPCM_VOLUME_L1, 0);
		soundbox_write_reg(SOUNDBOX_ADPCM_VOLUME_R1, AUDIO_VOLUME);
		soundbox_write_reg(SOUNDBOX_ADPCM_CONTROL, soundRate[rate] | SOUNDBOX_ADPCM_LINEAR0 | SOUNDBOX_ADPCM_LINEAR1);
		king_write_reg(KING_KS_CONTROL, kingRate[rate] | KING_KS_ENABLE0 | ((sChannels == 2) ? KING_KS_ENABLE1 : 0));
	}

	rainbow_write_reg(RAINBOW_SCROLL_L, 0);
	rainbow_write_reg(RAINBOW_SCROLL_H, 0);
	rainbow_write_reg(RAINBOW_CONTROL, RAINBOW_ENABLE);
	king_write_reg32(KING_KR_ADDRESS, RING_ADDRESS(sFrame[0].video));
	king_write_reg(KING_KR_START, KR_TOP);
	king_write_reg(KING_KR_BLOCKS, sHead.mix.blocks);
	king_write_reg(KING_KR_CONTROL, KING_KR_ENABLE);
}
//--------------------------------------------------------------------------------------------------
// movieUpdate
// Desc		: 1/60 秒進める。垂直帰線期間に入ったら、すぐに呼ぶ
// Param	: なし
// Return	: MOVIE_*
//--------------------------------------------------------------------------------------------------
int movieUpdate(void)
{
	int frame;
	int shown;

	sTime++;
	frame = sTime / sInterval;
	if (frame >= sFrameCount) {
		return (MOVIE_END);
	}

	// 今の時間のコマが来ていなければ、来ている中で一番新しいコマを出す。進めないと、輪が空かず、次が読めない
	shown = sShown;
	while ((shown < frame) && IsReceived(sFrame[shown + 1].video + sFrame[shown + 1].videoSize)) {
		shown++;
	}
	if (shown != frame) {
		sLate++;
	}
	if (shown != sShown) {
		king_write_reg32(KING_KR_ADDRESS, RING_ADDRESS(sFrame[shown].video));
		sShown = shown;
	}
	if (sChannels > 0) {
		UpdateAudio(sShown);
	}
	return (UpdateCd());
}
//--------------------------------------------------------------------------------------------------
// movieStop
// Desc		: 止める。頼んでしまった分は、読み終わるのを待つ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void movieStop(void)
{
	StopChips();
	while ((sReceived < sRequested) && (cdPoll() == CD_BUSY)) {
		;
	}
	sRequested = sReceived;
	king_write_reg(KING_KRAM_PAGE, 0);
}
//--------------------------------------------------------------------------------------------------
// movieGetStatus
// Desc		: 今の様子を調べる
// Param	: 受け取るポインタ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void movieGetStatus(MOVIESTATUS *status)
{
	status->frame = sShown;
	status->count = sFrameCount;
	status->buffer = sReceived - UsedOffset();
	status->late = sLate;
}
