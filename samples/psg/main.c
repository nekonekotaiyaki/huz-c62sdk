//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: huz-mml で作った曲と効果音（.psg）を鳴らす
//			: 進めるのは psg.c の割り込み。ここがするのは、選ぶのと、鳴っている音を画面に出すことだけ
//			: 一覧は、build.sh が song/ と se/ のファイルから作る（data.c）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include "data.h"
#include "pad.h"
#include "psg.h"
#include "screen.h"
#include "text.h"

#define	LINE_TITLE			(1)
#define	LINE_SONG			(4)
#define	LINE_SE				(6)
#define	LINE_TRACK			(10)
#define	LINE_GUIDE			(24)
#define	LEFT				(1)
#define	WIDTH				(30)

#define	LEVEL_MAX			(8)			// 音を出した瞬間の、棒の長さ
#define	LEVEL_TIME			(5)			// 棒が1つ縮むまでのフレーム数

// 周波数レジスタの値。1オクターブ上がると、半分になる
#define	FREQUENCY_B1		(1812)
#define	NAME_COUNT			(12)

typedef struct _METER {
	int count;
	int frame;							// 今の音になってからのフレーム数
	int frequency;						// 画面に出ているもの
	int level;
	int isLent;
} METER;

// 1番低いオクターブの、周波数レジスタの値
static const short sFrequencies[NAME_COUNT] = { 3421, 3229, 3047, 2876, 2715, 2562, 2419, 2283, 2155, 2034, 1920, 1812 };
static const char *const sNames[NAME_COUNT] = {
	"ド　　", "ド＃　", "レ　　", "レ＃　", "ミ　　", "ファ　", "ファ＃", "ソ　　", "ソ＃　", "ラ　　", "ラ＃　", "シ　　",
};

static METER sMeters[PSG_TRACKS];

static char *AddNote(char *p, int frequency);
static void ShowData(int line, const char *head, const DATA *data);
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
// ShowData
// Desc		: 曲か効果音の名前を出す
// Param	: 行
//			: 前に付ける字
//			: 曲か効果音
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowData(int line, const char *head, const DATA *data)
{
	char text[TEXT_SIZE];

	textAdd(textAdd(text, head), data->name);
	textLine(LEFT + 1, line, WIDTH - 2, TEXT_NORMAL, text);
}
//--------------------------------------------------------------------------------------------------
// ShowTrack
// Desc		: 1トラックの、今の音と棒を出す。効果音に貸していれば、赤くする。変わったときだけ描く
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
	int isLent;
	int i;

	meter = &sMeters[no];
	frequency = psgFrequency(no);
	isLent = psgIsLent(no);
	if (meter->count != psgCount(no)) {
		meter->count = psgCount(no);
		meter->frame = 0;
	}
	level = (frequency == 0) ? 0 : (LEVEL_MAX - meter->frame / LEVEL_TIME);
	if ((frequency != 0) && (level < 1)) {
		level = 1;
	}
	meter->frame++;
	if (!isForced && (frequency == meter->frequency) && (level == meter->level) && (isLent == meter->isLent)) {
		return;
	}
	meter->frequency = frequency;
	meter->level = level;
	meter->isLent = isLent;

	p = textAddNumber(text, no, 1, ' ');
	p = textAdd(p, "  ");
	p = AddNote(p, frequency);
	p = textAdd(p, " ");
	for (i = 0; i < level; i++) {
		p = textAdd(p, "■");
	}
	textLine(LEFT + 1, LINE_TRACK + no * TEXT_LINE_H, WIDTH - 2, isLent ? TEXT_WARN : ((frequency != 0) ? TEXT_TITLE : TEXT_DIM), text);
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: 曲と効果音を選んで鳴らす
// Param	: なし
// Return	: 0
//--------------------------------------------------------------------------------------------------
int main(void)
{
	int song;
	int se;
	int isPlaying;
	int i;

	irq_write_reg(IRQ_MASK, IRQ_ALL);
	irq_enable();
	screenInit();
	padInit();
	psgInit();

	textLine(LEFT, LINE_TITLE, WIDTH, TEXT_TITLE, "PSG で鳴らす　　　SELECT：終わる");
	textWindow(LEFT, LINE_SONG - 1, WIDTH, TEXT_LINE_H * 2 + 2, TEXT_NORMAL);
	textWindow(LEFT, LINE_TRACK - 1, WIDTH, PSG_TRACKS * TEXT_LINE_H + 2, TEXT_NORMAL);
	textLine(LEFT, LINE_GUIDE, WIDTH, TEXT_DIM, "左右：曲　　　I：再生と停止");
	textLine(LEFT, LINE_GUIDE + TEXT_LINE_H, WIDTH, TEXT_DIM, "上下：効果音　II：鳴らす");

	song = 0;
	se = 0;
	psgPlay(gSongs[song].data);
	isPlaying = psgIsPlaying();
	ShowData(LINE_SONG, "曲　　　再生　", &gSongs[song]);
	ShowData(LINE_SE, "効果音　　　　", &gSes[se]);
	for (i = 0; i < PSG_TRACKS; i++) {
		ShowTrack(i, 1);
	}

	for (;;) {
		screenWait();
		padUpdate();
		if ((padTrigger() & KPORT_PAD_SELECT) != 0) {
			break;
		}

		// 曲
		if ((padTrigger() & KPORT_PAD_1) != 0) {
			if (psgIsPlaying()) {
				psgStop();
			}
			else {
				psgPlay(gSongs[song].data);
			}
		}
		if ((padTrigger() & (KPORT_PAD_LEFT | KPORT_PAD_RIGHT)) != 0) {
			song += ((padTrigger() & KPORT_PAD_RIGHT) != 0) ? 1 : (gSongCount - 1);
			song %= gSongCount;
			psgPlay(gSongs[song].data);
			isPlaying = -1;
		}
		if (isPlaying != psgIsPlaying()) {		// くり返さない曲は、ひとりでに終わる
			isPlaying = psgIsPlaying();
			ShowData(LINE_SONG, isPlaying ? "曲　　　再生　" : "曲　　　停止　", &gSongs[song]);
		}

		// 効果音。選んだときも鳴らす
		if ((padTrigger() & (KPORT_PAD_UP | KPORT_PAD_DOWN)) != 0) {
			se += ((padTrigger() & KPORT_PAD_DOWN) != 0) ? 1 : (gSeCount - 1);
			se %= gSeCount;
			ShowData(LINE_SE, "効果音　　　　", &gSes[se]);
		}
		if ((padTrigger() & (KPORT_PAD_UP | KPORT_PAD_DOWN | KPORT_PAD_2)) != 0) {
			psgPlaySe(gSes[se].data);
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
