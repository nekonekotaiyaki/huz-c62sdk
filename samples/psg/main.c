//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: huz-mml で作った曲（.psg）を鳴らす
//			: 曲は psg.c が割り込みで進める。ここがするのは、曲を選ぶのと、鳴っている音を画面に出すことだけ
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include "pad.h"
#include "psg.h"
#include "screen.h"
#include "text.h"

#define	LINE_TITLE			(1)
#define	LINE_SONG			(5)
#define	LINE_TRACK			(9)
#define	LINE_GUIDE			(24)
#define	LEFT				(1)
#define	WIDTH				(30)

#define	LEVEL_MAX			(8)			// 音を出した瞬間の、棒の長さ
#define	LEVEL_TIME			(5)			// 棒が1つ縮むまでのフレーム数

// 周波数レジスタの値。1オクターブ上がると、半分になる
#define	FREQUENCY_B1		(1812)
#define	NAME_COUNT			(12)

extern const unsigned char gMinuet[];
extern const unsigned char gTones[];

typedef struct _SONG {
	const char *name;
	const unsigned char *data;
} SONG;

typedef struct _METER {
	int count;
	int frame;							// 今の音になってからのフレーム数
	int frequency;						// 画面に出ているもの
	int level;
} METER;

static const SONG sSongs[] = {
	{ "メヌエット（ペツォールト）", gMinuet },
	{ "音色を順番に", gTones },
};
#define	SONG_COUNT			(sizeof(sSongs) / sizeof(sSongs[0]))

// 1番低いオクターブの、周波数レジスタの値
static const short sFrequencies[NAME_COUNT] = { 3421, 3229, 3047, 2876, 2715, 2562, 2419, 2283, 2155, 2034, 1920, 1812 };
static const char *const sNames[NAME_COUNT] = {
	"ド　　", "ド＃　", "レ　　", "レ＃　", "ミ　　", "ファ　", "ファ＃", "ソ　　", "ソ＃　", "ラ　　", "ラ＃　", "シ　　",
};

static METER sMeters[PSG_TRACKS];

static char *AddNote(char *p, int frequency);
static void ShowSong(int no);
static void ShowTrack(int no, int isForced);

//--------------------------------------------------------------------------------------------------
// AddNote
// Desc		: 音の名前とオクターブを足す
// Param	: 足すところ
//			: 周波数レジスタの値
// Return	: 終わりの 0 のところ
//--------------------------------------------------------------------------------------------------
static char *AddNote(char *p, int frequency)
{
	int octave;
	int i;

	if (frequency == 0) {
		return (textAdd(p, "　　　 "));
	}
	if (frequency == PSG_NOISE) {
		return (textAdd(p, "ノイズ "));
	}
	octave = 1;
	while (frequency < FREQUENCY_B1 - 50) {
		frequency *= 2;
		octave++;
	}
	// 高い音ほど値が粗いので、一番近いものを選ぶ
	for (i = 0; i < NAME_COUNT - 1; i++) {
		if (frequency * 2 > sFrequencies[i] + sFrequencies[i + 1]) {
			break;
		}
	}
	p = textAdd(p, sNames[i]);
	return (textAddNumber(p, octave, 1, ' '));
}
//--------------------------------------------------------------------------------------------------
// ShowSong
// Desc		: 曲の名前を出す
// Param	: 曲の番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowSong(int no)
{
	char text[TEXT_SIZE];
	char *p;

	p = textAdd(text, psgIsPlaying() ? "再生　" : "停止　");
	textAdd(p, sSongs[no].name);
	textLine(LEFT + 1, LINE_SONG, WIDTH - 2, TEXT_NORMAL, text);
}
//--------------------------------------------------------------------------------------------------
// ShowTrack
// Desc		: 1トラックの、今の音と棒を出す。変わったときだけ描く
// Param	: トラック番号
//			: 変わっていなくても描くなら 0 以外
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowTrack(int no, int isForced)
{
	char text[TEXT_SIZE];
	METER *meter;
	char *p;
	int frequency;
	int level;
	int i;

	meter = &sMeters[no];
	frequency = psgFrequency(no);
	if (meter->count != psgCount(no)) {
		meter->count = psgCount(no);
		meter->frame = 0;
	}
	level = (frequency == 0) ? 0 : (LEVEL_MAX - meter->frame / LEVEL_TIME);
	if ((frequency != 0) && (level < 1)) {
		level = 1;
	}
	meter->frame++;
	if (!isForced && (frequency == meter->frequency) && (level == meter->level)) {
		return;
	}
	meter->frequency = frequency;
	meter->level = level;

	p = textAddNumber(text, no, 1, ' ');
	p = textAdd(p, "  ");
	p = AddNote(p, frequency);
	p = textAdd(p, " ");
	for (i = 0; i < level; i++) {
		p = textAdd(p, "■");
	}
	textLine(LEFT + 1, LINE_TRACK + no * TEXT_LINE_H, WIDTH - 2, (frequency != 0) ? TEXT_TITLE : TEXT_DIM, text);
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: 曲を選んで鳴らす
// Param	: なし
// Return	: 0
//--------------------------------------------------------------------------------------------------
int main(void)
{
	int song;
	int isPlaying;
	int i;

	irq_write_reg(IRQ_MASK, IRQ_ALL);
	irq_enable();
	screenInit();
	padInit();
	psgInit();

	textLine(LEFT, LINE_TITLE, WIDTH, TEXT_TITLE, "PSG で鳴らす");
	textWindow(LEFT, LINE_SONG - 1, WIDTH, TEXT_LINE_H + 2, TEXT_NORMAL);
	textWindow(LEFT, LINE_TRACK - 1, WIDTH, PSG_TRACKS * TEXT_LINE_H + 2, TEXT_NORMAL);
	textLine(LEFT, LINE_GUIDE, WIDTH, TEXT_DIM, "左右：曲を選ぶ　I：再生と停止");
	textLine(LEFT, LINE_GUIDE + TEXT_LINE_H, WIDTH, TEXT_DIM, "SELECT：終わる");

	song = 0;
	psgPlay(sSongs[song].data);
	isPlaying = psgIsPlaying();
	ShowSong(song);
	for (i = 0; i < PSG_TRACKS; i++) {
		ShowTrack(i, 1);
	}

	for (;;) {
		screenWait();
		padUpdate();
		if ((padTrigger() & KPORT_PAD_SELECT) != 0) {
			break;
		}
		if ((padTrigger() & KPORT_PAD_1) != 0) {
			if (psgIsPlaying()) {
				psgStop();
			}
			else {
				psgPlay(sSongs[song].data);
			}
		}
		if ((padTrigger() & (KPORT_PAD_LEFT | KPORT_PAD_RIGHT)) != 0) {
			song += ((padTrigger() & KPORT_PAD_RIGHT) != 0) ? 1 : (SONG_COUNT - 1);
			song %= SONG_COUNT;
			psgPlay(sSongs[song].data);
			ShowSong(song);
		}
		if (isPlaying != psgIsPlaying()) {		// くり返さない曲は、ひとりでに終わる
			isPlaying = !isPlaying;
			ShowSong(song);
		}
		for (i = 0; i < PSG_TRACKS; i++) {
			ShowTrack(i, 0);
		}
	}

	psgExit();
	screenExit();
	irq_disable();
	return (0);
}
