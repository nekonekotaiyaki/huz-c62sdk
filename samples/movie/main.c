//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: CD から読みながら、動画を再生する見本
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "cd.h"
#include "movie.h"
#include "pad.h"
#include "screen.h"
#include "text.h"

// インフォメーションブロック（セクター1）の、ゲームが自由に使えるところ。build.sh が、動画の位置を入れておく
#define	INFO_SECTOR			(1)
#define	INFO_USER			(0x400 / 4)
#define	INFO_MAGIC			(0x49564F4D)	// "MOVI"

#define	LINE_STATUS			(26)
#define	LINE_GUIDE			(28)
#define	STATUS_INTERVAL		(10)			// 様子を書き直す間隔（1/60 秒単位）

// Play の結果
#define	PLAY_END			(0)
#define	PLAY_RESTART		(1)
#define	PLAY_EXIT			(2)
#define	PLAY_ERROR			(3)

static int sInfo[CD_SECTOR_SIZE / 4];
static int sShowStatus;						// 様子を出している

static int WaitButton(int buttons);
static void ShowMessage(const char *line0, const char *line1);
static void ShowStatus(void);
static int FindMovie(void);
static int Play(void);

//--------------------------------------------------------------------------------------------------
// WaitButton
// Desc		: ボタンが押されるまで待つ
// Param	: 待つボタン（KPORT_PAD_*）
// Return	: 押されたボタン
//--------------------------------------------------------------------------------------------------
static int WaitButton(int buttons)
{
	do {
		screenWait();
		padUpdate();
	} while ((padTrigger() & buttons) == 0);
	return (padTrigger() & buttons);
}
//--------------------------------------------------------------------------------------------------
// ShowMessage
// Desc		: 画面の真ん中に、2行出す
// Param	: 1行目
//			: 2行目
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowMessage(const char *line0, const char *line1)
{
	textClear(0, 0, TEXT_W, TEXT_H);
	textWindow(3, 12, 26, 6, TEXT_NORMAL);
	textLine(4, 13, 24, TEXT_NORMAL, line0);
	textLine(4, 15, 24, TEXT_DIM, line1);
}
//--------------------------------------------------------------------------------------------------
// ShowStatus
// Desc		: 再生の様子を、下に出す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowStatus(void)
{
	MOVIESTATUS status;
	char text[TEXT_SIZE];
	char *p;

	movieGetStatus(&status);
	p = textAdd(text, "KRAM");
	p = textAddNumber(p, status.buffer / 1024, 4, ' ');
	p = textAdd(p, "KB  コマ");
	p = textAddNumber(p, status.frame + 1, 4, ' ');
	p = textAdd(p, "/");
	p = textAddNumber(p, status.count, 1, ' ');
	p = textAdd(p, "  遅れ");
	textAddNumber(p, status.late, 3, ' ');
	textLine(0, LINE_STATUS, TEXT_W, (status.late > 0) ? TEXT_WARN : TEXT_NORMAL, text);
}
//--------------------------------------------------------------------------------------------------
// FindMovie
// Desc		: ディスクの中の、動画の位置を調べる
// Param	: なし
// Return	: セクターの番号。見つからなければ -1（わけは、画面に出す）
//--------------------------------------------------------------------------------------------------
static int FindMovie(void)
{
	int result;

	result = cdInit();
	if (result == CD_NO_DISC) {
		ShowMessage("CDが入っていません", "movie.cde を入れてください");
		return (-1);
	}
	if ((result != CD_OK) || (cdRead(INFO_SECTOR, sInfo, 1) != CD_OK) || (sInfo[INFO_USER] != INFO_MAGIC)) {
		ShowMessage("このCDには、動画がありません", "movie.cde を入れてください");
		return (-1);
	}
	return (sInfo[INFO_USER + 1]);
}
//--------------------------------------------------------------------------------------------------
// Play
// Desc		: 最初から再生する
// Param	: なし
// Return	: PLAY_*
//--------------------------------------------------------------------------------------------------
static int Play(void)
{
	int result;
	int pad;
	int time;

	screenShowMovie(0);
	textClear(0, 0, TEXT_W, TEXT_H);
	textLine(21, LINE_GUIDE, 11, TEXT_DIM, "読み込み中");
	if (movieLoad() != 0) {
		movieStop();
		return (PLAY_ERROR);
	}
	textClear(0, 0, TEXT_W, TEXT_H);
	if (sShowStatus) {
		textLine(0, LINE_GUIDE, TEXT_W, TEXT_DIM, "I:けす  RUN:最初から  II:おわる");
	}

	// 待っていた間の時間は、なかったことにして、次の帰線期間から始める
	screenSync();
	screenWait();
	movieStart();

	result = PLAY_END;
	for (time = 0; ; time++) {
		screenWait();
		if (time == 1) {
			screenShowMovie(1);					// 1コマ目が、HuC6271 に届いてから出す
		}
		pad = movieUpdate();
		if (pad != MOVIE_PLAYING) {
			result = (pad == MOVIE_END) ? PLAY_END : PLAY_ERROR;
			break;
		}

		padUpdate();
		pad = padTrigger();
		if ((pad & KPORT_PAD_1) != 0) {
			sShowStatus = !sShowStatus;
			if (sShowStatus) {
				textLine(0, LINE_GUIDE, TEXT_W, TEXT_DIM, "I:けす  RUN:最初から  II:おわる");
			}
			else {
				textClear(0, LINE_STATUS, TEXT_W, TEXT_H - LINE_STATUS);
			}
		}
		if ((pad & KPORT_PAD_RUN) != 0) {
			result = PLAY_RESTART;
			break;
		}
		if ((pad & KPORT_PAD_2) != 0) {
			result = PLAY_EXIT;
			break;
		}
		if (sShowStatus && ((time % STATUS_INTERVAL) == 0)) {
			ShowStatus();
		}
	}
	movieStop();
	return (result);
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: 始まり
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void main(void)
{
	int sector;
	int result;

	sShowStatus = 1;
	screenInit();
	padInit();

	for (;;) {
		sector = FindMovie();
		if (sector >= 0) {
			if (movieOpen(sector) == 0) {
				do {
					result = Play();
				} while (result == PLAY_RESTART);
			}
			else {
				result = PLAY_ERROR;
			}
			screenShowMovie(0);
			if (result == PLAY_EXIT) {
				break;
			}
			ShowMessage((result == PLAY_ERROR) ? "動画を読めませんでした" : "おわり", "RUN:もう一度  II:おわる");
		}
		if ((WaitButton(KPORT_PAD_RUN | KPORT_PAD_2) & KPORT_PAD_2) != 0) {
			break;
		}
	}
	screenExit();
}
