//--------------------------------------------------------------------------------------------------
// File		: saveui.c
// Desc		: セーブとロードの画面
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "draw.h"
#include "menu.h"
#include "pad.h"
#include "save.h"
#include "saveui.h"
#include "sound.h"
#include "text.h"

// 画面の並び（タイル）
#define	WINDOW_X			(1)
#define	WINDOW_Y			(2)
#define	WINDOW_W			(30)
#define	WINDOW_H			(26)
#define	LINE_X				(2)
#define	LINE_W				(28)
#define	TITLE_Y				(3)
#define	DRIVE_X				(3)			// 本体とカードの、選ぶところ
#define	DRIVE_Y				(6)
#define	DRIVE_W				(12)
#define	DRIVE_STEP			(14)
#define	FREE_Y				(9)
#define	SLOT_X				(5)
#define	SLOT_Y				(12)
#define	SLOT_W				(24)
#define	SLOT_STEP			(3)
#define	MESSAGE_Y			(22)		// 2行
#define	POPUP_X				(18)
#define	POPUP_Y				(12)
#define	POPUP_W				(11)

#define	CURSOR_X			(22)		// 選んでいるスロットを指す魚（ドット）
#define	CURSOR_SWING		(3)			// 揺れる間隔。フレーム数で、2の何乗か

#define	KB					(1024)

typedef struct _SAVEUI {
	int				mode;
	unsigned char	*data;
	int				size;
	void			(*label)(char *text, const void *data);
	int				state;								// 選んでいる場所が使えるか（SAVE_*）
	int				freeBytes;
	int				slotState[SAVE_SLOT_COUNT];
	unsigned char	slot[SAVE_SLOT_COUNT][SAVE_DATA_MAX];
} SAVEUI;

static const char *const sDriveName[SAVE_DRIVE_COUNT] = { "本体", "カード" };
static const char *const sYesNo[] = { "いいえ", "はい" };
static const char *const sEdit[] = { "コピー", "削除", "やめる" };
#define	EDIT_COPY			(0)
#define	EDIT_DELETE			(1)

static SAVEUI sUi;
static int sDrive;					// 選んでいる場所。次に開いたときも、ここから
static int sSlot;
static int sFrame;

static void ReadDrive(void);
static void ShowDrive(void);
static void ShowSlot(int slot);
static void ShowAll(void);
static void ShowMessage(int color, const char *line0, const char *line1);
static void ShowGuide(void);
static void DrawCursor(void);
static void WaitButton(void);
static int Confirm(const char *line0, const char *line1);
static void ShowError(int result, int drive);
static int IsUsed(int slot);
static int DoSave(void);
static int DoLoad(void);
static void DoCopy(void);
static void DoDelete(void);
static void DoFormat(void);
static void DoEdit(void);

//--------------------------------------------------------------------------------------------------
// ReadDrive
// Desc		: 選んでいる場所の、空きとデータを全部読む
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ReadDrive(void)
{
	int i;

	sUi.state = saveCheck(sDrive, &sUi.freeBytes);
	for (i = 0; i < SAVE_SLOT_COUNT; i++) {
		sUi.slotState[i] = (sUi.state == SAVE_OK) ? saveRead(sDrive, i, sUi.slot[i], sUi.size) : SAVE_EMPTY;
	}
}
//--------------------------------------------------------------------------------------------------
// ShowDrive
// Desc		: 場所の名前と、空きを出す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowDrive(void)
{
	char text[TEXT_SIZE];
	char *p;
	int i;

	for (i = 0; i < SAVE_DRIVE_COUNT; i++) {
		textLine(DRIVE_X + i * DRIVE_STEP, DRIVE_Y, DRIVE_W, (i == sDrive) ? TEXT_SELECT : TEXT_DIM, sDriveName[i]);
	}
	text[0] = 0;
	if (sUi.state == SAVE_OK) {
		p = textAdd(text, "空き ");
		if (sUi.freeBytes >= KB) {
			p = textAddNumber(p, sUi.freeBytes / KB, 1, ' ');
			textAdd(p, "KB");
		}
		else {
			p = textAddNumber(p, sUi.freeBytes, 1, ' ');
			textAdd(p, "バイト");
		}
	}
	textLine(LINE_X + 1, FREE_Y, LINE_W - 2, TEXT_NORMAL, text);
}
//--------------------------------------------------------------------------------------------------
// ShowSlot
// Desc		: スロットを1つ出す
// Param	: スロットの番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowSlot(int slot)
{
	char text[TEXT_SIZE];
	char *p;
	int color;

	p = textAddNumber(text, slot + 1, 1, ' ');
	p = textAdd(p, " ");
	color = (slot == sSlot) ? TEXT_SELECT : TEXT_NORMAL;
	switch (sUi.slotState[slot]) {
	case SAVE_OK:
		sUi.label(p, sUi.slot[slot]);
		break;
	case SAVE_EMPTY:
		textAdd(p, "−−データなし−−");
		color = (slot == sSlot) ? TEXT_SELECT : TEXT_DIM;
		break;
	case SAVE_BROKEN:
		textAdd(p, "データが壊れています");
		break;
	default:
		textAdd(p, "読めません");
		break;
	}
	textLine(SLOT_X, SLOT_Y + slot * SLOT_STEP, SLOT_W, color, text);
}
//--------------------------------------------------------------------------------------------------
// ShowAll
// Desc		: 画面を全部描き直す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowAll(void)
{
	int i;

	textWindow(WINDOW_X, WINDOW_Y, WINDOW_W, WINDOW_H, TEXT_NORMAL);
	textLine(LINE_X, TITLE_Y, LINE_W, TEXT_TITLE, (sUi.mode == SAVEUI_SAVE) ? "セーブ　どこに残しますか" : "ロード　どこから始めますか");
	ShowDrive();
	if (sUi.state == SAVE_OK) {
		for (i = 0; i < SAVE_SLOT_COUNT; i++) {
			ShowSlot(i);
		}
	}
	else if (sUi.state == SAVE_NO_CARD) {
		textLine(SLOT_X, SLOT_Y, SLOT_W, TEXT_DIM, "カードがありません");
	}
	else if (sUi.state == SAVE_NOT_FORMATTED) {
		textLine(SLOT_X, SLOT_Y, SLOT_W, TEXT_DIM, "初期化されていません");
	}
	else {
		textLine(SLOT_X, SLOT_Y, SLOT_W, TEXT_DIM, "使えません");
	}
	ShowGuide();
}
//--------------------------------------------------------------------------------------------------
// ShowMessage
// Desc		: 下の2行に、説明を出す
// Param	: TEXT_*
//			: 1行目
//			: 2行目
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowMessage(int color, const char *line0, const char *line1)
{
	textLine(LINE_X, MESSAGE_Y, LINE_W, color, line0);
	textLine(LINE_X, MESSAGE_Y + TEXT_LINE_H, LINE_W, color, line1);
}
//--------------------------------------------------------------------------------------------------
// ShowGuide
// Desc		: ボタンの説明を出す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowGuide(void)
{
	const char *decide;

	if (sUi.state == SAVE_OK) {
		decide = (sUi.mode == SAVEUI_SAVE) ? "I:セーブ　II:もどる" : "I:ロード　II:もどる";
		ShowMessage(TEXT_NORMAL, decide, "RUN:コピーと削除　左右:場所");
	}
	else if ((sUi.state == SAVE_NOT_FORMATTED) && (sDrive == SAVE_CARD)) {
		ShowMessage(TEXT_NORMAL, "I:カードを初期化　II:もどる", "左右:場所");
	}
	else if (sUi.state == SAVE_NOT_FORMATTED) {
		// 本体には、ほかのゲームのデータもある。ゲームからは初期化しない
		ShowMessage(TEXT_NORMAL, "本体のメニューで初期化できます", "II:もどる　左右:場所");
	}
	else {
		ShowMessage(TEXT_NORMAL, "II:もどる", "左右:場所");
	}
}
//--------------------------------------------------------------------------------------------------
// DrawCursor
// Desc		: 選んでいるスロットの左に、魚を出す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawCursor(void)
{
	sFrame++;
	if (sUi.state == SAVE_OK) {
		drawCursor(CURSOR_X + (((sFrame >> CURSOR_SWING) & 3) == 1) - (((sFrame >> CURSOR_SWING) & 3) == 3), (SLOT_Y + sSlot * SLOT_STEP) * 8);
	}
}
//--------------------------------------------------------------------------------------------------
// WaitButton
// Desc		: 説明を読んでもらって、ボタンを待つ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void WaitButton(void)
{
	do {
		DrawCursor();
		menuFrame();
	} while ((padTrigger() & (KPORT_PAD_1 | KPORT_PAD_2 | KPORT_PAD_RUN)) == 0);
}
//--------------------------------------------------------------------------------------------------
// Confirm
// Desc		: 確かめる。始めは「いいえ」を選んでおく
// Param	: 1行目
//			: 2行目
// Return	: 「はい」なら 0 以外
//--------------------------------------------------------------------------------------------------
static int Confirm(const char *line0, const char *line1)
{
	int answer;

	ShowMessage(TEXT_WARN, line0, line1);
	answer = menuChoose(POPUP_X, POPUP_Y, POPUP_W, sYesNo, 2, 0);
	ShowAll();
	return (answer == 1);
}
//--------------------------------------------------------------------------------------------------
// ShowError
// Desc		: できなかったわけを出して、ボタンを待つ
// Param	: SAVE_*
//			: 使おうとした場所
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowError(int result, int drive)
{
	char text[TEXT_SIZE];
	char *p;
	int space;

	soundPlay(SOUND_ERROR);
	switch (result) {
	case SAVE_EMPTY:
		ShowMessage(TEXT_WARN, "データがありません", "");
		break;
	case SAVE_BROKEN:
		ShowMessage(TEXT_WARN, "データが壊れています", "RUN から削除できます");
		break;
	case SAVE_FULL:
		saveCheck(drive, &space);
		p = textAdd(text, "あと ");
		p = textAddNumber(p, saveNeed(drive, sUi.size) - space, 1, ' ');
		textAdd(p, " バイト要ります");
		ShowMessage(TEXT_WARN, (drive == SAVE_CARD) ? "カードの空きが足りません" : "本体の空きが足りません", text);
		break;
	case SAVE_NO_CARD:
		ShowMessage(TEXT_WARN, "カードがありません", "");
		break;
	case SAVE_NOT_FORMATTED:
		ShowMessage(TEXT_WARN, (drive == SAVE_CARD) ? "カードが初期化されていません" : "本体が初期化されていません", "");
		break;
	default:
		ShowMessage(TEXT_WARN, "できませんでした", "");
		break;
	}
	WaitButton();
	ReadDrive();			// カードが抜かれたかもしれないので、調べ直す
	ShowAll();
}
//--------------------------------------------------------------------------------------------------
// IsUsed
// Desc		: スロットに、上書きすると消えるものがあるか
// Param	: スロットの番号
// Return	: あれば 0 以外
//--------------------------------------------------------------------------------------------------
static int IsUsed(int slot)
{
	return (sUi.slotState[slot] != SAVE_EMPTY);
}
//--------------------------------------------------------------------------------------------------
// DoSave
// Desc		: 選んでいるスロットにセーブする
// Param	: なし
// Return	: できたら 0 以外
//--------------------------------------------------------------------------------------------------
static int DoSave(void)
{
	int result;

	if (IsUsed(sSlot) && !Confirm("前のデータに上書きします", "よろしいですか")) {
		return (0);
	}
	ShowMessage(TEXT_WARN, "セーブしています", "電源を切らないでください");
	DrawCursor();
	menuFrame();			// 書いている間は止まるので、先に説明を画面に出す
	result = saveWrite(sDrive, sSlot, sUi.data, sUi.size);
	if (result != SAVE_OK) {
		ShowError(result, sDrive);
		return (0);
	}
	soundPlay(SOUND_DONE);
	ReadDrive();
	ShowAll();
	ShowMessage(TEXT_TITLE, "セーブしました", "");
	WaitButton();
	return (1);
}
//--------------------------------------------------------------------------------------------------
// DoLoad
// Desc		: 選んでいるスロットからロードする
// Param	: なし
// Return	: できたら 0 以外
//--------------------------------------------------------------------------------------------------
static int DoLoad(void)
{
	int result;

	result = saveRead(sDrive, sSlot, sUi.data, sUi.size);
	if (result != SAVE_OK) {
		ShowError(result, sDrive);
		return (0);
	}
	soundPlay(SOUND_DONE);
	return (1);
}
//--------------------------------------------------------------------------------------------------
// DoCopy
// Desc		: 選んでいるスロットを、もう片方の場所の、同じ番号にコピーする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DoCopy(void)
{
	char text[TEXT_SIZE];
	char *p;
	int target;
	int space;
	int result;

	if (sUi.slotState[sSlot] != SAVE_OK) {
		ShowError(sUi.slotState[sSlot], sDrive);
		return;
	}
	target = SAVE_DRIVE_COUNT - 1 - sDrive;
	result = saveCheck(target, &space);
	if (result != SAVE_OK) {
		ShowError(result, target);
		return;
	}

	// コピー先に、もうあるか。読む先は、選んでいるデータを壊さないように、別に用意する
	{
		unsigned char old[SAVE_DATA_MAX];

		result = saveRead(target, sSlot, old, sUi.size);
	}
	if (result != SAVE_EMPTY) {
		p = textAdd(text, sDriveName[target]);
		p = textAdd(p, "の");
		p = textAddNumber(p, sSlot + 1, 1, ' ');
		textAdd(p, "に、もうデータがあります");
		if (!Confirm(text, "上書きしますか")) {
			return;
		}
	}

	ShowMessage(TEXT_WARN, "コピーしています", "電源を切らないでください");
	DrawCursor();
	menuFrame();
	result = saveWrite(target, sSlot, sUi.slot[sSlot], sUi.size);
	if (result != SAVE_OK) {
		ShowError(result, target);
		return;
	}
	soundPlay(SOUND_DONE);
	ShowMessage(TEXT_TITLE, (target == SAVE_CARD) ? "カードにコピーしました" : "本体にコピーしました", "");
	WaitButton();
	ShowGuide();
}
//--------------------------------------------------------------------------------------------------
// DoDelete
// Desc		: 選んでいるスロットを削除する
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DoDelete(void)
{
	int result;

	if (!Confirm("このデータを削除します", "よろしいですか")) {
		return;
	}
	result = saveDelete(sDrive, sSlot);
	if (result != SAVE_OK) {
		ShowError(result, sDrive);
		return;
	}
	soundPlay(SOUND_DONE);
	ReadDrive();
	ShowAll();
	ShowMessage(TEXT_TITLE, "削除しました", "");
	WaitButton();
	ShowGuide();
}
//--------------------------------------------------------------------------------------------------
// DoFormat
// Desc		: カードを初期化する。中のものが全部消えるので、2回確かめる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DoFormat(void)
{
	int result;

	if (!Confirm("カードを初期化します", "中のデータは全部消えます") || !Confirm("本当に初期化しますか", "元には戻せません")) {
		return;
	}
	ShowMessage(TEXT_WARN, "初期化しています", "電源を切らないでください");
	menuFrame();
	result = saveFormat(SAVE_CARD);
	if (result != SAVE_OK) {
		ShowError(result, SAVE_CARD);
		return;
	}
	soundPlay(SOUND_DONE);
	ReadDrive();
	ShowAll();
	ShowMessage(TEXT_TITLE, "初期化しました", "");
	WaitButton();
	ShowGuide();
}
//--------------------------------------------------------------------------------------------------
// DoEdit
// Desc		: コピーか削除を選んでもらう
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DoEdit(void)
{
	int action;

	if (!IsUsed(sSlot)) {
		ShowError(SAVE_EMPTY, sDrive);
		return;
	}
	action = menuChoose(POPUP_X, POPUP_Y, POPUP_W, sEdit, 3, 0);
	ShowAll();
	if (action == EDIT_COPY) {
		DoCopy();
	}
	if (action == EDIT_DELETE) {
		DoDelete();
	}
}
//--------------------------------------------------------------------------------------------------
// saveuiOpen
// Desc		: セーブとロードの画面を出す
// Param	: SAVEUI_*
//			: セーブするもの。ロードできたときは、ここに入る
//			: そのバイト数
//			: 一覧に出す字を作る関数
// Return	: セーブかロードができたら 0 以外。やめたら 0
//--------------------------------------------------------------------------------------------------
int saveuiOpen(int mode, void *data, int size, void (*label)(char *text, const void *data))
{
	int isDone;
	int next;
	int old;
	int pad;

	sUi.mode = mode;
	sUi.data = (unsigned char *)data;
	sUi.size = size;
	sUi.label = label;
	ReadDrive();
	ShowAll();

	isDone = 0;
	while (!isDone) {
		DrawCursor();
		menuFrame();
		pad = padTrigger();
		if ((pad & KPORT_PAD_2) != 0) {
			soundPlay(SOUND_CANCEL);
			break;
		}
		if ((pad & (KPORT_PAD_LEFT | KPORT_PAD_RIGHT)) != 0) {
			soundPlay(SOUND_CURSOR);
			sDrive = SAVE_DRIVE_COUNT - 1 - sDrive;
			ReadDrive();
			ShowAll();
			continue;
		}
		if (sUi.state != SAVE_OK) {
			if (((pad & KPORT_PAD_1) != 0) && (sUi.state == SAVE_NOT_FORMATTED) && (sDrive == SAVE_CARD)) {
				DoFormat();
			}
			continue;
		}

		next = sSlot;
		if ((pad & KPORT_PAD_UP) != 0) {
			next = (sSlot > 0) ? (sSlot - 1) : (SAVE_SLOT_COUNT - 1);
		}
		if ((pad & KPORT_PAD_DOWN) != 0) {
			next = (sSlot < SAVE_SLOT_COUNT - 1) ? (sSlot + 1) : 0;
		}
		if (next != sSlot) {
			soundPlay(SOUND_CURSOR);
			old = sSlot;
			sSlot = next;
			ShowSlot(old);
			ShowSlot(next);
			continue;
		}
		if ((pad & KPORT_PAD_1) != 0) {
			isDone = (mode == SAVEUI_SAVE) ? DoSave() : DoLoad();
		}
		else if ((pad & KPORT_PAD_RUN) != 0) {
			DoEdit();
		}
	}
	textClear(WINDOW_X, WINDOW_Y, WINDOW_W, WINDOW_H);
	return (isDone);
}
