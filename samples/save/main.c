//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: 猫が、部屋と庭を散歩して、魚を拾うゲーム。セーブとロードの見本
//			: 保存するのは SAVEDATA の中身だけ。どう保存するかは save.c、画面は saveui.c にある
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "art.h"
#include "draw.h"
#include "menu.h"
#include "pad.h"
#include "save.h"
#include "saveui.h"
#include "scene.h"
#include "sound.h"
#include "text.h"

// 保存するもの。これだけあれば、続きから始められる
typedef struct _SAVEDATA {
	int	place;				// SCENE_*
	int	x;					// 猫の位置（左上）
	int	y;
	int	fish;				// 拾った魚の数
	int	frames;				// 遊んだ時間
} SAVEDATA;

#define	CAT_SPEED			(2)
#define	CAT_WALK_FRAMES		(8)				// 足を替える間隔
#define	CAT_HAPPY_FRAMES	(20)
#define	FOOT_X				(ART_CAT_SIZE / 2)	// 足の位置。猫の左上から
#define	FOOT_Y				(ART_CAT_SIZE - 2)
#define	FOOT_W				(8)				// 足の幅の半分

#define	FIELD_RIGHT			(SCENE_W * 8)
#define	FIELD_BOTTOM		(SCENE_H * 8)
#define	GATE_MARGIN			(10)			// 出入り口から出たときの、足の位置

#define	FISH_MAX			(3)
#define	FISH_WAIT			(90)			// 次の魚が出るまでのフレーム数
#define	FISH_TRY			(32)			// 置く場所を探す回数
#define	PICK_X				(16)			// 足からこの距離なら、拾える
#define	PICK_Y				(12)

#define	FPS					(60)
#define	FRAMES_MAX			(FPS * 60 * 100 - 1)	// 99分59秒まで
#define	FISH_COUNT_MAX		(9999)

typedef struct _FISH {
	int	wait;				// 0 なら、出ている
	int	x;					// 真ん中
	int	y;
} FISH;

// タイトルとメニューの並び
#define	TITLE_START			(0)
#define	TITLE_LOAD			(1)
#define	TITLE_EXIT			(2)
static const char *const sTitleItems[] = { "はじめから", "つづきから", "おわる" };
#define	PAUSE_SAVE			(0)
#define	PAUSE_LOAD			(1)
#define	PAUSE_TITLE			(2)
static const char *const sPauseItems[] = { "セーブ", "ロード", "タイトルへ", "とじる" };

static SAVEDATA sData;
static FISH sFish[FISH_MAX];
static int sLeft;					// 左を向いている
static int sWalk;					// 歩いているフレーム数
static int sHappy;					// 喜んでいる残りのフレーム数
static int sShown;					// 上の行に出している秒数。-1 なら、描き直す
static unsigned int sRandom;

static int Random(int count);
static void MakeLabel(char *text, const void *data);
static int CanStand(int x, int y);
static void PutFish(FISH *fish);
static void EnterPlace(void);
static void DrawPlace(void);
static void ShowStatus(void);
static void UpdateCat(void);
static void UpdateFish(void);
static int Pause(void);
static int Title(void);
static void Play(void);

//--------------------------------------------------------------------------------------------------
// Random
// Desc		: でたらめな数を作る
// Param	: いくつまで
// Return	: 0 から、いくつまで - 1
//--------------------------------------------------------------------------------------------------
static int Random(int count)
{
	sRandom = sRandom * 1103515245 + 12345;
	return ((int)((sRandom >> 16) & 0x7FFF) % count);
}
//--------------------------------------------------------------------------------------------------
// MakeLabel
// Desc		: セーブデータの一覧に出す字を作る。上の行にも使う
// Param	: 作る先
//			: SAVEDATA
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeLabel(char *text, const void *data)
{
	const SAVEDATA *save;
	int seconds;

	save = (const SAVEDATA *)data;
	seconds = save->frames / FPS;
	text = textAdd(text, gScenes[save->place].name);
	text = textAdd(text, " さかな");
	text = textAddNumber(text, save->fish, 4, ' ');
	text = textAdd(text, "ひき ");
	text = textAddNumber(text, seconds / 60, 2, ' ');
	text = textAdd(text, ":");
	textAddNumber(text, seconds % 60, 2, '0');
}
//--------------------------------------------------------------------------------------------------
// CanStand
// Desc		: 足をそこに置けるか
// Param	: X（ドット）
//			: Y
// Return	: 置けるなら 0 以外
//--------------------------------------------------------------------------------------------------
static int CanStand(int x, int y)
{
	const RECT *block;

	if ((x < 0) || (x >= FIELD_RIGHT) || (y < 0) || (y >= FIELD_BOTTOM - 4)) {
		return (0);
	}
	for (block = gScenes[sData.place].block; block->w != 0; block++) {
		if ((x + FOOT_W > block->x) && (x - FOOT_W < block->x + block->w) && (y >= block->y) && (y < block->y + block->h)) {
			return (0);
		}
	}
	return (1);
}
//--------------------------------------------------------------------------------------------------
// PutFish
// Desc		: 魚を、歩けるところのどこかに置く
// Param	: 魚
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void PutFish(FISH *fish)
{
	int i;

	for (i = 0; i < FISH_TRY; i++) {
		fish->x = 32 + Random(FIELD_RIGHT - 64);
		fish->y = 100 + Random(FIELD_BOTTOM - 112);
		if (CanStand(fish->x, fish->y)) {
			fish->wait = 0;
			return;
		}
	}
	fish->wait = 1;			// 見つからなければ、次のフレームで、また探す
}
//--------------------------------------------------------------------------------------------------
// EnterPlace
// Desc		: sData の場所に入る。始めるときと、場所を移ったときと、ロードしたとき
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void EnterPlace(void)
{
	int i;

	drawScene(sData.place);
	for (i = 0; i < FISH_MAX; i++) {
		PutFish(&sFish[i]);
	}
	sWalk = 0;
	sHappy = 0;
	sShown = -1;
}
//--------------------------------------------------------------------------------------------------
// DrawPlace
// Desc		: 猫と魚を描く。メニューを出している間も、menuFrame から呼ばれる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawPlace(void)
{
	int pose;
	int i;

	pose = ((sWalk / CAT_WALK_FRAMES) & 1) ? ART_CAT_WALK1 : ART_CAT_WALK0;
	drawCat(sData.x, sData.y, (sHappy > 0) ? ART_CAT_HAPPY : pose, sLeft);
	for (i = 0; i < FISH_MAX; i++) {
		if (sFish[i].wait == 0) {
			drawFish(sFish[i].x - ART_FISH_SIZE / 2, sFish[i].y - ART_FISH_SIZE / 2);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// ShowStatus
// Desc		: 上の行に、場所、魚の数、時間を出す。変わったときだけ描く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowStatus(void)
{
	char text[TEXT_SIZE + 16];
	int length;

	if (sShown == sData.frames / FPS) {
		return;
	}
	sShown = sData.frames / FPS;
	MakeLabel(text, &sData);
	for (length = 0; text[length] != 0; length++) {
		;
	}
	textAdd(text + length, "  RUN:メニュー");
	textLine(0, 0, TEXT_W, TEXT_NORMAL, text);
}
//--------------------------------------------------------------------------------------------------
// UpdateCat
// Desc		: 猫を動かす。出入り口から出たら、もう片方の場所へ移る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void UpdateCat(void)
{
	int pad;
	int dx;
	int dy;
	int footX;
	int footY;

	pad = padNow();
	dx = (((pad & KPORT_PAD_RIGHT) != 0) - ((pad & KPORT_PAD_LEFT) != 0)) * CAT_SPEED;
	dy = (((pad & KPORT_PAD_DOWN) != 0) - ((pad & KPORT_PAD_UP) != 0)) * CAT_SPEED;
	if (dx != 0) {
		sLeft = (dx < 0);
	}
	sWalk = ((dx != 0) || (dy != 0)) ? (sWalk + 1) : 0;
	if (sHappy > 0) {
		sHappy--;
	}

	// 横と縦を別々に調べると、壁に沿って歩ける
	footX = sData.x + FOOT_X;
	footY = sData.y + FOOT_Y;
	if (CanStand(footX + dx, footY)) {
		footX += dx;
	}
	if (CanStand(footX, footY + dy)) {
		footY += dy;
	}
	sData.x = footX - FOOT_X;
	sData.y = footY - FOOT_Y;

	if ((sData.place == SCENE_ROOM) && (footX >= FIELD_RIGHT - GATE_MARGIN)) {
		sData.place = SCENE_GARDEN;
		sData.x = GATE_MARGIN + CAT_SPEED - FOOT_X;
		EnterPlace();
	}
	else if ((sData.place == SCENE_GARDEN) && (footX <= GATE_MARGIN)) {
		sData.place = SCENE_ROOM;
		sData.x = FIELD_RIGHT - GATE_MARGIN - CAT_SPEED - FOOT_X;
		EnterPlace();
	}
}
//--------------------------------------------------------------------------------------------------
// UpdateFish
// Desc		: 近くの魚を拾う。拾ったら、しばらくして、別のところに出す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void UpdateFish(void)
{
	FISH *fish;
	int dx;
	int dy;
	int i;

	for (i = 0; i < FISH_MAX; i++) {
		fish = &sFish[i];
		if (fish->wait > 0) {
			fish->wait--;
			if (fish->wait == 0) {
				PutFish(fish);
			}
			continue;
		}
		dx = sData.x + FOOT_X - fish->x;
		dy = sData.y + FOOT_Y - fish->y;
		if ((dx > -PICK_X) && (dx < PICK_X) && (dy > -PICK_Y) && (dy < PICK_Y)) {
			fish->wait = FISH_WAIT;
			if (sData.fish < FISH_COUNT_MAX) {
				sData.fish++;
			}
			sHappy = CAT_HAPPY_FRAMES;
			sShown = -1;
			soundPlay(SOUND_FISH);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// Pause
// Desc		: メニューを出す
// Param	: なし
// Return	: タイトルに戻るなら 0 以外
//--------------------------------------------------------------------------------------------------
static int Pause(void)
{
	int select;

	soundPlay(SOUND_DECIDE);
	select = menuChoose(9, 9, 14, sPauseItems, 4, 0);
	textClear(9, 9, 14, MENU_HEIGHT(4));
	if (select == PAUSE_SAVE) {
		saveuiOpen(SAVEUI_SAVE, &sData, sizeof(sData), MakeLabel);
	}
	if (select == PAUSE_LOAD) {
		if (saveuiOpen(SAVEUI_LOAD, &sData, sizeof(sData), MakeLabel)) {
			EnterPlace();
		}
	}
	return (select == PAUSE_TITLE);
}
//--------------------------------------------------------------------------------------------------
// Title
// Desc		: タイトル画面。sData に、始めるときの状態を入れて戻る
// Param	: なし
// Return	: 終わるなら 0
//--------------------------------------------------------------------------------------------------
static int Title(void)
{
	int select;

	sData.place = SCENE_GARDEN;
	sData.x = 44;
	sData.y = 150;
	sData.fish = 0;
	sData.frames = 0;
	sLeft = 0;
	textClear(0, 0, TEXT_W, TEXT_H);
	EnterPlace();
	select = 0;
	for (;;) {
		textWindow(7, 4, 18, 6, TEXT_NORMAL);
		textLine(8, 5, 16, TEXT_TITLE, "　猫のおさんぽ");
		textLine(8, 7, 16, TEXT_NORMAL, "セーブとロードの見本");
		select = menuChoose(9, 12, 14, sTitleItems, 3, (select < 0) ? 0 : select);
		if (select == TITLE_EXIT) {
			return (0);
		}
		if (select == TITLE_START) {
			sData.place = SCENE_ROOM;
			sData.x = 112;
			sData.y = 130;
			break;
		}
		if (select == TITLE_LOAD) {
			textClear(0, 0, TEXT_W, TEXT_H);
			if (saveuiOpen(SAVEUI_LOAD, &sData, sizeof(sData), MakeLabel)) {
				break;
			}
		}
	}
	textClear(0, 0, TEXT_W, TEXT_H);
	return (1);
}
//--------------------------------------------------------------------------------------------------
// Play
// Desc		: 散歩する。タイトルに戻るまで
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Play(void)
{
	EnterPlace();
	for (;;) {
		ShowStatus();
		menuFrame();
		if (((padTrigger() & KPORT_PAD_RUN) != 0) && Pause()) {
			return;
		}
		UpdateCat();
		UpdateFish();
		Random(2);				// 歩き方で、魚の出る場所が変わる
		if (sData.frames < FRAMES_MAX) {
			sData.frames++;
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
	sRandom = 1;
	padInit();
	soundInit();
	drawInit();
	saveInit();
	menuSetBack(DrawPlace);
	while (Title()) {
		Play();
	}
	soundExit();
	drawExit();
}
