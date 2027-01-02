//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: BG の見本帳。ページをめくると、KING の BG の使い方が1つずつ出る
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/irq.h>
#include "pad.h"
#include "page.h"
#include "raster.h"
#include "screen.h"
#include "text.h"

#define	LINE_TITLE			(1)
#define	LINE_STATUS			(3)
#define	LINE_GUIDE			(28)
#define	STATUS_INTERVAL		(30)		// 様子を書き直す間隔（フレーム）

static const PAGE sPages[] = {
	{ "ラスター多重スクロール", "左右 速さ  上下 波  III 種明かし  IV 電柱", seaInit, seaUpdate },
	{ "迷路板（回転と拡大）", "左右 回す  上下 拡大  III 次の迷路", boardInit, boardUpdate },
	{ "雲の上の線路（奥へ延びる地面）", "左右 曲がる  上下 速さ  III 上がる", roadInit, roadUpdate },
	{ "松明（穴の空いた影）", "十字 歩く  III 穴の形  IV 灯を消す", torchInit, torchUpdate },
	{ "水に沈む町（セロファン）", "左右 ボート  上下 水位  III 色  IV 光", waterInit, waterUpdate },
};
#define	PAGE_COUNT			(sizeof(sPages) / sizeof(sPages[0]))

static void OpenPage(int no);
static void ShowStatus(int idle);

//--------------------------------------------------------------------------------------------------
// OpenPage
// Desc		: ページを開く
// Param	: ページの番号（0 から）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void OpenPage(int no)
{
	char text[TEXT_SIZE];
	char *p;

	rasterExit();
	screenReset();
	textClear(0, 0, TEXT_W, TEXT_H);
	rasterInit();
	sPages[no].init();
	p = textAddNumber(text, no + 1, 1, ' ');
	p = textAdd(p, "　");
	textAdd(p, sPages[no].title);
	textLine(0, LINE_TITLE, TEXT_W, TEXT_TITLE, text);
	textLine(0, LINE_STATUS, TEXT_W, TEXT_NORMAL, "");
	textLine(0, LINE_GUIDE, TEXT_W, TEXT_NORMAL, sPages[no].guide);
	screenSync();
}
//--------------------------------------------------------------------------------------------------
// ShowStatus
// Desc		: CPU の残りと、割り込みの回数を出す
// Param	: CPU の残り（0〜100）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowStatus(int idle)
{
	char text[TEXT_SIZE];
	char *p;

	p = textAdd(text, "CPU の残り ");
	p = textAddNumber(p, idle, 3, ' ');
	p = textAdd(p, "%　割り込み ");
	p = textAddNumber(p, rasterCount(), 3, ' ');
	textAdd(p, " 回");
	textLine(0, LINE_STATUS, TEXT_W, TEXT_NORMAL, text);
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: ページをめくる
// Param	: なし
// Return	: 0
//--------------------------------------------------------------------------------------------------
int main(void)
{
	int page;
	int isText;
	int isStatus;
	int frame;
	int idle;

	irq_write_reg(IRQ_MASK, IRQ_ALL);
	irq_enable();
	screenInit();
	padInit();

	page = 0;
	isText = 1;
	isStatus = 1;
	frame = 0;
	idle = 100;
	OpenPage(page);

	for (;;) {
		screenWait();
		if (!isStatus && (screenIdle() < idle)) {		// 一番忙しかった画面を出す。字を描いた画面は、数えない
			idle = screenIdle();
		}
		isStatus = 0;
		padUpdate();
		if ((padTrigger() & KPORT_PAD_SELECT) != 0) {
			break;
		}
		if ((padTrigger() & (KPORT_PAD_1 | KPORT_PAD_2)) != 0) {
			page += ((padTrigger() & KPORT_PAD_1) != 0) ? 1 : (PAGE_COUNT - 1);
			page %= PAGE_COUNT;
			OpenPage(page);
			frame = 0;
			idle = 100;
			isStatus = 1;
		}
		if ((padTrigger() & KPORT_PAD_RUN) != 0) {
			isText = !isText;
			screenShowText(isText);
		}
		sPages[page].update();

		frame++;
		if (frame == STATUS_INTERVAL) {
			frame = 0;
			ShowStatus(idle);
			idle = 100;
			isStatus = 1;
		}
	}

	rasterExit();
	screenExit();
	irq_disable();
	return (0);
}
