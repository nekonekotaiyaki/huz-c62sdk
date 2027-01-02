//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: スミロドン 対 モア。HuC6270 を2個使う、格闘ゲームの試作
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include "../psg/psg.h"
#include "bar.h"
#include "brain.h"
#include "fighter.h"
#include "file.h"
#include "pad.h"
#include "raster.h"
#include "screen.h"
#include "seat.h"
#include "stage.h"
#include "text.h"

// 字の場所（タイル）
#define	LINE_NAME			(1)
#define	LINE_INFO			(5)
#define	LINE_MESSAGE		(9)
#define	MESSAGE_X			(6)
#define	MESSAGE_W			(20)
#define	NAME_W				(10)
#define	INFO_INTERVAL		(30)			// 様子を書き直す間隔（フレーム）

// 進み具合
#define	STEP_READY			(0)
#define	STEP_FIGHT			(1)
#define	STEP_END			(2)
#define	READY_TIME			(90)
#define	FALL_TIME			(24)			// 決まってから、勝ち負けの格好をするまで
#define	END_TIME			(300)

// III で、見せるチップを変える
#define	VIEW_BOTH			(0)
#define	VIEW_FRONT			(1)
#define	VIEW_BACK			(2)
#define	VIEW_COUNT			(3)

static int sStep;
static int sTime;
static int sIsMoa;							// 自分がモア
static int sIsInfo;
static int sView;
static int sShown;							// 「上位」と書いてあるほう。-1 なら、書き直す
static int sIsDrawn;						// 字を描いたフレーム。CPU の残りを、数えない

static void StartRound(void);
static int ReadInput(void);
static void ShowMessage(const char *text, const char *more);
static void ShowWho(void);
static void ShowStatus(int idle, int sent);
static void SetView(int view);
static void Judge(void);

//--------------------------------------------------------------------------------------------------
// StartRound
// Desc		: 最初から始める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void StartRound(void)
{
	const ANIMAL *player;
	const ANIMAL *enemy;

	player = sIsMoa ? &gMoa : &gSmilodon;
	enemy = sIsMoa ? &gSmilodon : &gMoa;
	fighterStart(player, enemy);
	barReset();
	textLine(1, LINE_NAME, NAME_W, TEXT_TITLE, player->name);
	textLine(TEXT_W - 1 - NAME_W, LINE_NAME, NAME_W, TEXT_TITLE, enemy->name);
	ShowMessage("用意", "");
	sStep = STEP_READY;
	sTime = 0;
	sShown = -1;
	screenSync();
	sIsDrawn = 1;
}
//--------------------------------------------------------------------------------------------------
// ReadInput
// Desc		: パッドを、入力に直す
// Param	: なし
// Return	: INPUT_*
//--------------------------------------------------------------------------------------------------
static int ReadInput(void)
{
	int input;

	input = 0;
	if ((padNow() & KPORT_PAD_LEFT) != 0) {
		input |= INPUT_LEFT;
	}
	if ((padNow() & KPORT_PAD_RIGHT) != 0) {
		input |= INPUT_RIGHT;
	}
	if ((padTrigger() & KPORT_PAD_1) != 0) {
		input |= INPUT_ATTACK1;
	}
	if ((padTrigger() & KPORT_PAD_2) != 0) {
		input |= INPUT_ATTACK2;
	}
	return (input);
}
//--------------------------------------------------------------------------------------------------
// ShowMessage
// Desc		: 画面の真ん中に、1行出す
// Param	: 文字列。空なら、消す
//			: 続き
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowMessage(const char *text, const char *more)
{
	char line[TEXT_SIZE];

	if (*text == 0) {
		textClear(MESSAGE_X, LINE_MESSAGE, MESSAGE_W, TEXT_LINE_H);
		return;
	}
	textAdd(textAdd(textAdd(line, "　　　"), text), more);
	textLine(MESSAGE_X, LINE_MESSAGE, MESSAGE_W, TEXT_TITLE, line);
}
//--------------------------------------------------------------------------------------------------
// ShowWho
// Desc		: どちらの HuC6270 に、誰が出ているかを書く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowWho(void)
{
	char line[TEXT_SIZE];
	char *p;

	p = textAdd(line, "上位 ");
	p = textAdd(p, fighterGet(fighterFront())->animal->name);
	p = textAdd(p, "　下位 ");
	textAdd(p, fighterGet(fighterFront() ^ 1)->animal->name);
	textLine(0, LINE_INFO, TEXT_W, TEXT_NORMAL, line);
}
//--------------------------------------------------------------------------------------------------
// ShowStatus
// Desc		: CPU の残りと、VRAM に送った量を書く
// Param	: CPU の残り（0〜100）
//			: 1画面で送ったワード数の、一番多いとき
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowStatus(int idle, int sent)
{
	char line[TEXT_SIZE];
	char *p;

	p = textAdd(line, "CPU の残り ");
	p = textAddNumber(p, idle, 3, ' ');
	p = textAdd(p, "%　送った絵 ");
	p = textAddNumber(p, sent * 2, 5, ' ');
	textAdd(p, " バイト");
	textLine(0, LINE_INFO + TEXT_LINE_H, TEXT_W, TEXT_NORMAL, line);
}
//--------------------------------------------------------------------------------------------------
// SetView
// Desc		: 見せるチップを決める
// Param	: VIEW_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SetView(int view)
{
	sView = view;
	screenShowChip(SCREEN_FRONT, view != VIEW_BACK);
	screenShowChip(SCREEN_BACK, view != VIEW_FRONT);
}
//--------------------------------------------------------------------------------------------------
// Judge
// Desc		: 始まりと、勝ち負けを進める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Judge(void)
{
	int loser;

	sTime++;
	if ((sStep == STEP_READY) && (sTime == READY_TIME)) {
		psgPlaySe(gStartPsg);
		ShowMessage("", "");
		sIsDrawn = 1;
		sStep = STEP_FIGHT;
	}
	else if (sStep == STEP_FIGHT) {
		if ((fighterGet(0)->life == 0) || (fighterGet(1)->life == 0)) {
			sStep = STEP_END;
			sTime = 0;
		}
	}
	else if (sStep == STEP_END) {
		loser = (fighterGet(0)->life == 0) ? 0 : 1;
		if (sTime == FALL_TIME) {
			fighterPose(loser, MOTION_DOWN);
			fighterPose(loser ^ 1, MOTION_WIN);
			ShowMessage(fighterGet(loser ^ 1)->animal->name, "の勝ち");
			sIsDrawn = 1;
		}
		if (sTime == END_TIME) {
			StartRound();
		}
	}
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: 2頭を戦わせる
// Param	: なし
// Return	: 0
//--------------------------------------------------------------------------------------------------
int main(void)
{
	int input;
	int frame;
	int idle;
	int sent;
	int most;

	irq_write_reg(IRQ_MASK, IRQ_ALL);
	irq_enable();
	screenInit();
	padInit();
	psgInit();
	seatInit();
	brainInit();
	fileClut(gFightClut, 0);
	fileClut(gFightClut, 1);
	filePictureToSup(gEffectSsg, SCREEN_FRONT, SCREEN_VRAM_EFFECT(SCREEN_FRONT));
	filePictureToSup(gEffectSsg, SCREEN_BACK, SCREEN_VRAM_EFFECT(SCREEN_BACK));
	stageInit();
	barInit();
	rasterInit();

	sIsMoa = 0;
	sIsInfo = 1;
	SetView(VIEW_BOTH);
	StartRound();
	frame = 0;
	idle = 100;
	most = 0;

	for (;;) {
		screenWait();
		if (!sIsDrawn && (screenIdle() < idle)) {		// 一番忙しかった画面を出す。字を描いた画面は、数えない
			idle = screenIdle();
		}
		sIsDrawn = 0;
		padUpdate();
		if ((padTrigger() & KPORT_PAD_SELECT) != 0) {
			break;
		}
		if ((padTrigger() & KPORT_PAD_3) != 0) {
			SetView((sView + 1) % VIEW_COUNT);
		}
		if ((padTrigger() & KPORT_PAD_4) != 0) {
			sIsMoa = !sIsMoa;
			StartRound();
		}
		if ((padTrigger() & KPORT_PAD_RUN) != 0) {
			sIsInfo = !sIsInfo;
			sShown = -1;
			textClear(0, LINE_INFO, TEXT_W, TEXT_LINE_H * 2);
			sIsDrawn = 1;
		}

		input = ReadInput();
		fighterUpdate((sStep == STEP_FIGHT) ? input : 0, (sStep == STEP_FIGHT) ? brainThink(1) : 0);
		Judge();
		fighterDraw();
		barDraw(0, fighterGet(0)->life);
		barDraw(1, fighterGet(1)->life);

		sent = seatSent();
		if (sent > most) {
			most = sent;
		}
		frame++;
		if (sIsInfo && (sShown != fighterFront())) {
			sShown = fighterFront();
			ShowWho();
			sIsDrawn = 1;
		}
		else if (sIsInfo && (frame >= INFO_INTERVAL)) {
			ShowStatus(idle, most);
			sIsDrawn = 1;
			frame = 0;
			idle = 100;
			most = 0;
		}
	}

	psgExit();
	rasterExit();
	screenExit();
	irq_disable();
	return (0);
}
