//--------------------------------------------------------------------------------------------------
// File		: game.c
// Desc		: 落ちてくる魚を、猫が受け止めるゲーム
//			: ここには、ゲームの中身だけがある。チップの使い方は、draw_*.c、pad.c、sound.c にある
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "art.h"
#include "draw.h"
#include "pad.h"
#include "sound.h"

// 位置と速さは、小数点の下 8 ビット
#define	FIX(value)			((value) << 8)
#define	INT(value)			((value) >> 8)

#define	CAT_Y				(170)		// 桟橋の上
#define	CAT_SPEED			(3)
#define	CAT_WALK_FRAMES		(6)			// 足を替える間隔
#define	CAT_HAPPY_FRAMES	(24)		// 喜んでいる長さ

#define	FISH_MAX			(8)
#define	FISH_FLOOR			(CAT_Y + 16)	// ここまで落ちたら、取り損ね
#define	FISH_GOLD_RATE		(8)			// 何匹に1匹、金の魚か
#define	SPEED_START			(FIX(1))
#define	SPEED_STEP			(5)			// 1匹ごとに速くなる量
#define	SPEED_MAX			(FIX(4))
#define	INTERVAL_START		(70)		// 魚が出る間隔（フレーム）
#define	INTERVAL_MIN		(28)

#define	LIFE_MAX			(3)
#define	SCORE_FISH			(10)
#define	SCORE_GOLD			(50)
#define	SCORE_DIGITS		(5)

// 猫の口のあたり。ここに魚の真ん中が入ったら、取れた
#define	CATCH_LEFT			(0)
#define	CATCH_RIGHT			(ART_CAT_SIZE)
#define	CATCH_TOP			(-4)
#define	CATCH_BOTTOM		(20)

// 魚の状態
#define	FISH_NONE			(0)
#define	FISH_FALL			(1)			// 落ちている
#define	FISH_CATCH			(2)			// 取った。しばらく見せて、消える

typedef struct _FISH {
	int	state;			// FISH_*
	int	kind;			// DRAW_FISH*
	int	x;
	int	y;				// 小数点の下 8 ビット
	int	speed;
	int	time;			// この状態になってからのフレーム数
} FISH;

static FISH sFish[FISH_MAX];
static int sCatX;
static int sCatLeft;				// 左を向いている
static int sCatWalk;				// 歩いているフレーム数
static int sCatHappy;				// 喜んでいる残りのフレーム数
static int sLife;
static int sSpeed;
static int sInterval;
static int sWait;					// 次の魚が出るまでのフレーム数
static long sScore;
static long sHigh;
static unsigned long sRandom;

static int Random(int count);
static void DrawNumber(int x, int y, long value);
static void Frame(void);
static void StartGame(void);
static void UpdateCat(void);
static void AddFish(void);
static void UpdateFish(void);
static void DrawAll(void);
static int Title(void);
static void Play(void);
static void GameOver(void);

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
// DrawNumber
// Desc		: 数を書く
// Param	: X（文字の数）
//			: Y
//			: 値
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawNumber(int x, int y, long value)
{
	char text[SCORE_DIGITS + 1];
	int i;

	text[SCORE_DIGITS] = 0;
	for (i = SCORE_DIGITS - 1; i >= 0; i--) {
		text[i] = '0' + (char)(value % 10);
		value /= 10;
	}
	drawText(x, y, text);
}
//--------------------------------------------------------------------------------------------------
// Frame
// Desc		: 1フレーム進める。画面に出して、パッドを読んで、音を進める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Frame(void)
{
	drawUpdate();
	padUpdate();
	soundUpdate();
	Random(2);				// 押すまでの時間で、毎回違うゲームになる
}
//--------------------------------------------------------------------------------------------------
// StartGame
// Desc		: ゲームを、最初の状態にする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void StartGame(void)
{
	int i;

	for (i = 0; i < FISH_MAX; i++) {
		sFish[i].state = FISH_NONE;
	}
	sCatX = (DRAW_W - ART_CAT_SIZE) / 2;
	sCatLeft = 0;
	sCatWalk = 0;
	sCatHappy = 0;
	sLife = LIFE_MAX;
	sSpeed = SPEED_START;
	sInterval = INTERVAL_START;
	sWait = INTERVAL_MIN;
	sScore = 0;
}
//--------------------------------------------------------------------------------------------------
// UpdateCat
// Desc		: 猫を動かす
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void UpdateCat(void)
{
	int pad;
	int dx;

	pad = padNow();
	dx = 0;
	if ((pad & KPORT_PAD_LEFT) != 0) {
		dx = -CAT_SPEED;
		sCatLeft = 1;
	}
	if ((pad & KPORT_PAD_RIGHT) != 0) {
		dx = CAT_SPEED;
		sCatLeft = 0;
	}
	sCatWalk = (dx != 0) ? (sCatWalk + 1) : 0;

	sCatX += dx;
	if (sCatX < 0) {
		sCatX = 0;
	}
	if (sCatX > DRAW_W - ART_CAT_SIZE) {
		sCatX = DRAW_W - ART_CAT_SIZE;
	}
	if (sCatHappy > 0) {
		sCatHappy--;
	}
}
//--------------------------------------------------------------------------------------------------
// AddFish
// Desc		: 時間が来たら、魚を1匹出す。出すたびに、少しずつ速く、間隔は短くなる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddFish(void)
{
	FISH *fish;
	int i;

	sWait--;
	if (sWait > 0) {
		return;
	}
	for (i = 0; i < FISH_MAX; i++) {
		fish = &sFish[i];
		if (fish->state == FISH_NONE) {
			fish->state = FISH_FALL;
			fish->kind = (Random(FISH_GOLD_RATE) == 0) ? DRAW_FISH_GOLD : DRAW_FISH;
			fish->x = Random(DRAW_W - ART_ITEM_SIZE);
			fish->y = FIX(-ART_ITEM_SIZE);
			fish->speed = sSpeed;
			if (fish->kind == DRAW_FISH_GOLD) {
				fish->speed += sSpeed / 2;
			}
			fish->time = 0;
			break;
		}
	}
	sWait = sInterval;
	if (sInterval > INTERVAL_MIN) {
		sInterval--;
	}
	if (sSpeed < SPEED_MAX) {
		sSpeed += SPEED_STEP;
	}
}
//--------------------------------------------------------------------------------------------------
// UpdateFish
// Desc		: 魚を動かして、猫が取ったか、落ちたかを調べる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void UpdateFish(void)
{
	FISH *fish;
	int x;
	int y;
	int i;

	for (i = 0; i < FISH_MAX; i++) {
		fish = &sFish[i];
		if (fish->state == FISH_NONE) {
			continue;
		}
		fish->time++;
		if (fish->state == FISH_CATCH) {
			if (fish->time >= DRAW_CATCH_FRAMES) {
				fish->state = FISH_NONE;
			}
			continue;
		}
		fish->y += fish->speed;

		x = fish->x + ART_ITEM_SIZE / 2 - sCatX;
		y = INT(fish->y) + ART_ITEM_SIZE / 2 - CAT_Y;
		if ((x >= CATCH_LEFT) && (x < CATCH_RIGHT) && (y >= CATCH_TOP) && (y < CATCH_BOTTOM)) {
			fish->state = FISH_CATCH;
			fish->time = 0;
			sCatHappy = CAT_HAPPY_FRAMES;
			sScore += (fish->kind == DRAW_FISH_GOLD) ? SCORE_GOLD : SCORE_FISH;
			if (sScore > sHigh) {
				sHigh = sScore;
			}
			soundPlay((fish->kind == DRAW_FISH_GOLD) ? SOUND_GOLD : SOUND_CATCH);
		}
		else if (INT(fish->y) >= FISH_FLOOR) {
			fish->state = FISH_NONE;
			sLife--;
			soundPlay(SOUND_MISS);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// DrawAll
// Desc		: 猫、魚、点数、残りの数を描く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawAll(void)
{
	int pose;
	int i;

	for (i = 0; i < sLife; i++) {
		drawHeart(DRAW_W - (i + 1) * (ART_ITEM_SIZE + 2) - 4, 4);
	}
	pose = ((sCatWalk / CAT_WALK_FRAMES) & 1) ? ART_CAT_WALK1 : ART_CAT_WALK0;
	if (sCatHappy > 0) {
		pose = ART_CAT_HAPPY;
	}
	for (i = 0; i < FISH_MAX; i++) {
		if (sFish[i].state == FISH_FALL) {
			drawFish(sFish[i].x, INT(sFish[i].y), sFish[i].kind, sFish[i].time);
		}
		if (sFish[i].state == FISH_CATCH) {
			drawCatch(sFish[i].x, INT(sFish[i].y), sFish[i].kind, sFish[i].time);
		}
	}
	drawCat(sCatX, CAT_Y, pose, sCatLeft);

	drawText(1, 1, "SCORE");
	DrawNumber(7, 1, sScore);
	drawText(14, 1, "HI");
	DrawNumber(17, 1, sHigh);
}
//--------------------------------------------------------------------------------------------------
// Title
// Desc		: タイトルの画面。RUN で始める。SELECT でやめる
// Param	: なし
// Return	: 0=やめる、1=始める
//--------------------------------------------------------------------------------------------------
static int Title(void)
{
	drawTextClear();
	drawText(9, 9, "CAT AND FISH");
	drawText(8, 15, "PUSH RUN BUTTON");
	drawText(7, 17, "SELECT ... EXIT");
	sLife = 0;
	for (;;) {
		DrawAll();
		drawFish(112, 92, DRAW_FISH, 0);
		drawFish(130, 92, DRAW_FISH_GOLD, 0);
		Frame();
		if ((padTrigger() & KPORT_PAD_RUN) != 0) {
			return (1);
		}
		if ((padTrigger() & KPORT_PAD_SELECT) != 0) {
			return (0);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// Play
// Desc		: ゲーム。残りがなくなるまで続ける
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Play(void)
{
	StartGame();
	drawTextClear();
	soundPlay(SOUND_START);
	while (sLife > 0) {
		UpdateCat();
		AddFish();
		UpdateFish();
		DrawAll();
		Frame();
	}
}
//--------------------------------------------------------------------------------------------------
// GameOver
// Desc		: 終わりの画面。RUN で、タイトルに戻る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void GameOver(void)
{
	drawText(11, 12, "GAME OVER");
	soundPlay(SOUND_OVER);
	do {
		DrawAll();
		Frame();
	} while ((padTrigger() & KPORT_PAD_RUN) == 0);
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: 入り口。戻ると、起動コードの exit で終わる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void main(void)
{
	sHigh = 0;
	sRandom = 1;
	StartGame();
	drawInit();
	padInit();
	soundInit();

	while (Title()) {
		Play();
		GameOver();
	}

	soundExit();
	drawExit();
}
