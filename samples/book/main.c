//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: CD からメインメモリに読み込む見本。ページをめくると、次の絵を CD から読む。読んでいる間も、画面は動く
//			:
//			: CD → メインメモリ（届いた分だけ、少しずつ）→ KRAM（出していないページに、少しずつ）→ 入れ替える
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "art.h"
#include "cd.h"
#include "files.h"						// build.sh が作る。ファイルの位置と大きさの表
#include "pad.h"
#include "screen.h"
#include "text.h"

// インフォメーションブロック（セクター1）の、ゲームが自由に使えるところ。この見本の CD かどうかを、これで見分ける
#define	INFO_SECTOR			(1)
#define	INFO_USER			(0x400 / 4)
#define	INFO_MAGIC			(0x4B4F4F42)	// "BOOK"

// お話は、1ページが2行
#define	STORY_LINES			(2)
#define	STORY_SECTORS_MAX	(2)

// 画面の下のほう（タイルの数）
#define	LINE_STORY			(22)
#define	LINE_RAIL			(28)
#define	RAIL_W				(25)
#define	PAGE_W				(TEXT_W - RAIL_W)

#define	SEND_LINES			(48)			// 1フレームに、絵を KRAM へ送る行の数

// 読み込みの段階
#define	STEP_IDLE			(0)
#define	STEP_CD				(1)				// CD → メインメモリ
#define	STEP_SEND			(2)				// メインメモリ → KRAM
#define	STEP_ERROR			(3)

// 機関車
#define	LOCO_Y				(LINE_RAIL * 8 - 3)
#define	LOCO_START			(-32)
#define	LOCO_SPEED			(6)				// 1フレームに進む、一番速いとき
#define	LOCO_HIDE			(RAIL_W * 8)	// ここから先は、線路がない
#define	CHIMNEY_X			(17)
#define	SMOKE_MAX			(12)
#define	SMOKE_INTERVAL		(5)
#define	SMOKE_LIFE			(24)

typedef struct _SMOKE {
	int	x;
	int	y;
	int	time;								// 0 なら、出ていない
} SMOKE;

// imageconv c6272 が作る絵（.kpic）の先頭。このあとに、点が並ぶ
typedef struct _PICTUREHEAD {
	unsigned char	type;
	unsigned char	bpp;
	unsigned short	reserved;
	unsigned short	w;
	unsigned short	h;
	unsigned int	size;
	unsigned int	clut;
} PICTUREHEAD;
#define	PICTURE_BPP			(16)
#define	PICTURE_SECTORS		((sizeof(PICTUREHEAD) + SCREEN_W * SCREEN_H * 2 + CD_SECTOR_SIZE - 1) / CD_SECTOR_SIZE)

// 読む先。セクターの大きさの倍数だけ、空けておく
static union {
	PICTUREHEAD		head;
	unsigned char	bytes[PICTURE_SECTORS * CD_SECTOR_SIZE];
} sPicture;
static char sStory[STORY_SECTORS_MAX * CD_SECTOR_SIZE + 1];
static int sInfo[CD_SECTOR_SIZE / 4];

static int sStep;
static int sPage;							// 出しているページ。まだなら -1
static int sNextPage;						// 読んでいるページ
static int sWantPage;						// 見たいページ。読んでいる途中でも、変えられる
static int sSendLine;						// 次に KRAM へ送る行
static int sTime;							// 読み始めてからの時間（フレーム）
static int sLate;							// その間に、間に合わなかったフレームの数

static int sLocoX;
static int sLocoStep;
static SMOKE sSmoke[SMOKE_MAX];

static void ShowMessage(const char *line0, const char *line1);
static int OpenDisc(void);
static void ShowStory(int page);
static void ShowPageNumber(void);
static void ShowResult(void);
static int IsPicture(void);
static void StartPage(int page);
static void UpdatePage(void);
static void UpdateLoco(void);
static int Read(void);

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
// OpenDisc
// Desc		: ディスクを確かめて、お話を読む。小さいので、終わるまで待つ読み方を使う
// Param	: なし
// Return	: 0=成功、-1=だめ（わけは、画面に出す）
//--------------------------------------------------------------------------------------------------
static int OpenDisc(void)
{
	int result;

	result = cdInit();
	if (result == CD_NO_DISC) {
		ShowMessage("CDが入っていません", "book.cde を入れてください");
		return (-1);
	}
	if ((result != CD_OK) || (cdRead(INFO_SECTOR, sInfo, 1) != CD_OK) || (sInfo[INFO_USER] != INFO_MAGIC)) {
		ShowMessage("このCDは、絵本ではありません", "book.cde を入れてください");
		return (-1);
	}
	if ((gFiles[FILE_STORY].count > STORY_SECTORS_MAX) || (cdRead(gFiles[FILE_STORY].sector, sStory, gFiles[FILE_STORY].count) != CD_OK)) {
		ShowMessage("CDを読めませんでした", "RUN:もう一度  II:おわる");
		return (-1);
	}
	sStory[gFiles[FILE_STORY].count * CD_SECTOR_SIZE] = 0;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// ShowStory
// Desc		: ページのお話を出す
// Param	: ページ
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowStory(int page)
{
	char text[TEXT_SIZE];
	const char *p;
	int line;
	int i;
	int k;

	// 前のページの分を、飛ばす
	p = sStory;
	for (line = page * STORY_LINES; (line > 0) && (*p != 0); p++) {
		if (*p == '\n') {
			line--;
		}
	}

	textWindow(0, LINE_STORY, TEXT_W, STORY_LINES * TEXT_LINE_H + 2, TEXT_NORMAL);
	for (i = 0; i < STORY_LINES; i++) {
		for (k = 0; (*p != 0) && (*p != '\n'); p++) {
			if (k < TEXT_SIZE - 1) {
				text[k++] = *p;
			}
		}
		text[k] = 0;
		if (*p != 0) {
			p++;
		}
		textLine(1, LINE_STORY + 1 + i * TEXT_LINE_H, TEXT_W - 2, TEXT_NORMAL, text);
	}
}
//--------------------------------------------------------------------------------------------------
// ShowPageNumber
// Desc		: 見たいページの番号を、右下に出す。読んでいる途中でも、押したらすぐ変わる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowPageNumber(void)
{
	char text[TEXT_SIZE];
	char *p;

	p = textAdd(text, "< ");
	p = textAddNumber(p, sWantPage + 1, 1, ' ');
	p = textAdd(p, "/");
	p = textAddNumber(p, FILE_PAGE_COUNT, 1, ' ');
	textAdd(p, " >");
	textLine(RAIL_W, LINE_RAIL, PAGE_W, (sWantPage == sPage) ? TEXT_NORMAL : TEXT_TITLE, text);
}
//--------------------------------------------------------------------------------------------------
// ShowResult
// Desc		: 読み込みにかかった時間を出す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowResult(void)
{
	char text[TEXT_SIZE];
	char *p;

	p = textAddNumber(text, gFiles[FILE_PAGE + sPage].count * CD_SECTOR_SIZE / 1024, 1, ' ');
	p = textAdd(p, "KB ");
	p = textAddNumber(p, sTime / 60, 1, ' ');
	p = textAdd(p, ".");
	p = textAddNumber(p, (sTime % 60) * 100 / 60, 2, '0');
	p = textAdd(p, "秒  コマ落ち ");
	textAddNumber(p, sLate, 1, ' ');
	textLine(0, LINE_RAIL, RAIL_W, (sLate > 0) ? TEXT_WARN : TEXT_DIM, text);
}
//--------------------------------------------------------------------------------------------------
// IsPicture
// Desc		: 読んだものが、画面と同じ大きさの、64K色の絵か
// Param	: なし
// Return	: そうなら 0 以外
//--------------------------------------------------------------------------------------------------
static int IsPicture(void)
{
	return ((sPicture.head.bpp == PICTURE_BPP) && (sPicture.head.w == SCREEN_W) && (sPicture.head.h == SCREEN_H));
}
//--------------------------------------------------------------------------------------------------
// StartPage
// Desc		: ページを読み始める
// Param	: ページ
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void StartPage(int page)
{
	sNextPage = page;
	sSendLine = 0;
	sTime = 0;
	sLate = 0;
	sStep = STEP_CD;
	cdStart(gFiles[FILE_PAGE + page].sector, sPicture.bytes, gFiles[FILE_PAGE + page].count);

	sLocoX = LOCO_START;
	screenRail(0, LINE_RAIL, RAIL_W);
}
//--------------------------------------------------------------------------------------------------
// UpdatePage
// Desc		: 読み込みを、1フレーム分進める。どの段階も、待たずに戻る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void UpdatePage(void)
{
	int lines;
	int result;

	switch (sStep) {
	case STEP_IDLE:
		if (sWantPage != sPage) {
			StartPage(sWantPage);
		}
		break;
	case STEP_CD:
		result = cdUpdate();
		if (result == CD_OK) {
			sStep = IsPicture() ? STEP_SEND : STEP_ERROR;
		}
		else if (result != CD_BUSY) {
			sStep = STEP_ERROR;
		}
		break;
	case STEP_SEND:
		// 送り終わった次のフレームの、帰線期間に入れ替える
		if (sSendLine >= SCREEN_H) {
			screenFlip();
			sPage = sNextPage;
			sStep = STEP_IDLE;
			ShowStory(sPage);
			ShowPageNumber();
			break;
		}
		lines = SCREEN_H - sSendLine;
		lines = (lines < SEND_LINES) ? lines : SEND_LINES;
		screenSendPicture((const unsigned short *)(&sPicture.head + 1), sSendLine, lines);
		sSendLine += lines;
		break;
	default:
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// UpdateLoco
// Desc		: 機関車を、読み込みの進み具合に合わせて走らせる。読み終わったら、そのまま通り過ぎる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void UpdateLoco(void)
{
	SMOKE *smoke;
	int target;
	int speed;
	int isEmit;
	int i;

	isEmit = 0;
	if (sLocoX < LOCO_HIDE) {
		target = LOCO_HIDE;
		if (sStep != STEP_IDLE) {
			target = LOCO_START + (LOCO_HIDE - LOCO_START) * cdGetCount() / gFiles[FILE_PAGE + sNextPage].count;
		}
		speed = (target - sLocoX + 7) / 8;
		speed = (speed < 1) ? 1 : ((speed < LOCO_SPEED) ? speed : LOCO_SPEED);	// 届かない間も、止まらずに進む
		sLocoX += speed;
		sLocoStep++;
		isEmit = ((sLocoStep % SMOKE_INTERVAL) == 0);
		if (sLocoX < LOCO_HIDE - ART_LOCO_W) {
			screenLoco(sLocoX, LOCO_Y, sLocoStep >> 1);
		}
		else {
			isEmit = 0;
			sLocoX = LOCO_HIDE;
			if (sStep != STEP_IDLE) {
				sLocoX = LOCO_HIDE - ART_LOCO_W - 1;
				screenLoco(sLocoX, LOCO_Y, sLocoStep >> 1);
			}
			else {
				ShowResult();
			}
		}
	}

	for (i = 0; i < SMOKE_MAX; i++) {
		smoke = &sSmoke[i];
		if (smoke->time > 0) {
			smoke->y -= 1;
			smoke->x -= (smoke->time & 1);
			smoke->time--;
			screenSmoke(smoke->x, smoke->y, (SMOKE_LIFE - 1 - smoke->time) * ART_SMOKE_COUNT / SMOKE_LIFE);
		}
		else if (isEmit) {
			smoke->x = sLocoX + CHIMNEY_X;
			smoke->y = LOCO_Y - 12;
			smoke->time = SMOKE_LIFE;
			isEmit = 0;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// Read
// Desc		: 絵本を読む
// Param	: なし
// Return	: 0=おわる、-1=CD を読めなくなった
//--------------------------------------------------------------------------------------------------
static int Read(void)
{
	int pad;
	int i;

	textClear(0, 0, TEXT_W, TEXT_H);
	for (i = 0; i < SMOKE_MAX; i++) {
		sSmoke[i].time = 0;
	}
	sLocoStep = 0;
	sStep = STEP_IDLE;
	sPage = -1;
	sWantPage = 0;
	ShowPageNumber();

	for (;;) {
		sLate += screenWait();
		sTime += (sStep != STEP_IDLE);
		UpdatePage();
		if (sStep == STEP_ERROR) {
			return (-1);
		}
		UpdateLoco();

		// 読んでいる途中でも、受け付ける。今のページを読み終わったら、最後に選んだページを読む
		padUpdate();
		pad = padTrigger();
		if (((pad & KPORT_PAD_RIGHT) != 0) && (sWantPage < FILE_PAGE_COUNT - 1)) {
			sWantPage++;
			ShowPageNumber();
		}
		if (((pad & KPORT_PAD_LEFT) != 0) && (sWantPage > 0)) {
			sWantPage--;
			ShowPageNumber();
		}
		if (((pad & KPORT_PAD_2) != 0) && (sStep == STEP_IDLE)) {
			return (0);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: 始まり
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void main(void)
{
	screenInit();
	padInit();

	for (;;) {
		if (OpenDisc() == 0) {
			if (Read() == 0) {
				break;
			}
			ShowMessage("CDを読めませんでした", "RUN:もう一度  II:おわる");
		}
		do {
			screenWait();
			padUpdate();
		} while ((padTrigger() & (KPORT_PAD_RUN | KPORT_PAD_2)) == 0);
		if ((padTrigger() & KPORT_PAD_2) != 0) {
			break;
		}
	}
	screenExit();
}
