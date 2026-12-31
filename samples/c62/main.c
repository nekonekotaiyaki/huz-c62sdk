//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: C62 を走らせて、駅の停止位置にぴったり止めるゲーム
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "loco.h"
#include "model.h"
#include "pad.h"
#include "smoke.h"
#include "sound.h"
#include "sprite.h"
#include "tick.h"
#include "view.h"
#include "world.h"

// ゲームの場面
#define	SCENE_TITLE			(0)
#define	SCENE_RUN			(1)
#define	SCENE_JUDGE			(2)			// 止まったところの点を見せている
#define	SCENE_RESULT		(3)

// 走り方。位置は 1m が 65536、速さは、それが 1tick で進む量
#define	POSITION_BITS		(8)			// 位置を、METER が 1m の値にする
#define	POSITION_M			(METER << POSITION_BITS)
#define	SPEED_M(m)			((m) * POSITION_M / TICK_SECOND)	// 秒速 m メートル
#define	SPEED_MAX			(SPEED_M(28))
#define	SPEED_KMH(speed)	((speed) / (POSITION_M / TICK_SECOND) * 36 / 10)
#define	POWER				(34)		// 1tick で増える速さ。速いほど、伸びなくなる
#define	DRAG				(1)
#define	BRAKE_START			(6)			// ブレーキは、押し続けると、だんだん強くなる
#define	BRAKE_MAX			(38)
#define	BRAKE_RELEASE		(3)
#define	TICKS_MAX			(6)			// 1枚で進める時間の上限

// 点。停止位置からのずれと、残り時間で決まる
#define	GAP_PERFECT			(CM(30))
#define	GAP_GREAT			(CM(100))
#define	GAP_GOOD			(CM(300))
#define	GAP_MAX				(CM(1000))	// これより行き過ぎたら、通過
#define	SCORE_TIME			(2)			// 残り1秒の点
#define	SCORE_RANK_S		(550)
#define	SCORE_RANK_A		(430)
#define	SCORE_RANK_B		(280)
#define	JUDGE_TICKS			(TICK_SECOND * 4)

// カメラ
#define	CAMERA_COUNT		(3)
#define	CAMERA_SPEED		(3)			// 切り替えの速さ。2の何乗分の1ずつ近づくか
#define	PITCH_MIN			(1)
#define	PITCH_MAX			(56)

#define	SMOKE_STEP			(8)			// 煙を出す間隔（tick）
#define	STEAM_STEP			(24)		// 止まっているとき
#define	CHUFF_COUNT			(4)			// 動輪が1周する間の「シュッ」の数

#define	CENTER(length, scale)	((SCREEN_W - (length) * 8 * (scale)) / 2)

typedef struct _CAMERA {
	int		x;				// 見るところ。機関車から、どれだけ前か
	int		y;
	int		yaw;
	int		pitch;
	int		distance;
} CAMERA;

// 後ろから、横から、前から
static const CAMERA sCameras[CAMERA_COUNT] = {
	{ CM(900), CM(230), 46, 9, CM(2700) },
	{ CM(300), CM(190), 4, 4, CM(2900) },
	{ CM(300), CM(200), -42, 7, CM(2500) },
};

// 次の駅までの時間（秒）
static const int sLimits[WORLD_STOP_COUNT] = { 40, 45, 40, 50, 45 };

static int sScene;
static int sSceneTick;			// 場面が変わってからの時間
static int sPosition;			// 機関車の真ん中の位置
static int sSpeed;
static int sBrake;
static int sStation;			// 次に止まる駅
static int sLimit;				// 残り時間（tick）
static int sScore;
static int sHigh;
static int sGap;				// 止まった位置のずれ。行き過ぎが正
static int sPoint;				// 今の駅の点
static int sTimePoint;
static int sSmokeTick;
static int sChuff;				// 「シュッ」を数える。変わったら鳴らす
static CAMERA sCamera;
static int sCameraNo;
static int sIsCameraMoving;		// 決まった向きへ動いている途中。向きを変えたら、そこで終わり

static int Abs(int value);
static void PutNumber(char *out, int value, int digits);
static void ChangeScene(int scene);
static void StartGame(void);
static void StartRun(void);
static int Remain(void);
static void Drive(int pad, int ticks);
static void Judge(void);
static void Effect(int pad, int ticks);
static void MoveCamera(int pad, int trigger, int ticks);
static void DrawText(void);

//--------------------------------------------------------------------------------------------------
// Abs
// Desc		: 絶対値を求める
// Param	: 値
// Return	: 絶対値
//--------------------------------------------------------------------------------------------------
static int Abs(int value)
{
	return ((value < 0) ? -value : value);
}
//--------------------------------------------------------------------------------------------------
// PutNumber
// Desc		: 数を、決まったけた数の字にする
// Param	: 出力先（終わりの 0 は書かない）
//			: 値（0以上）
//			: けた数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void PutNumber(char *out, int value, int digits)
{
	int i;

	for (i = digits - 1; i >= 0; i--) {
		out[i] = '0' + value % 10;
		value /= 10;
	}
}
//--------------------------------------------------------------------------------------------------
// ChangeScene
// Desc		: 場面を変える
// Param	: SCENE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ChangeScene(int scene)
{
	sScene = scene;
	sSceneTick = 0;
}
//--------------------------------------------------------------------------------------------------
// StartGame
// Desc		: 最初の駅に戻す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void StartGame(void)
{
	sPosition = (worldStop(0) - LOCO_FRONT) << POSITION_BITS;
	sSpeed = 0;
	sBrake = 0;
	sStation = 1;
	sScore = 0;
	smokeInit();
}
//--------------------------------------------------------------------------------------------------
// StartRun
// Desc		: 次の駅へ向けて出発する
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void StartRun(void)
{
	sLimit = sLimits[sStation - 1] * TICK_SECOND;
	ChangeScene(SCENE_RUN);
}
//--------------------------------------------------------------------------------------------------
// Remain
// Desc		: 次の停止位置までの長さを求める
// Param	: なし
// Return	: 長さ（METER が 1m）。行き過ぎたら負
//--------------------------------------------------------------------------------------------------
static int Remain(void)
{
	return (worldStop(sStation) - LOCO_FRONT - (sPosition >> POSITION_BITS));
}
//--------------------------------------------------------------------------------------------------
// Drive
// Desc		: 機関車を走らせる
// Param	: 押しているボタン
//			: 進める時間（tick）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Drive(int pad, int ticks)
{
	for (; ticks > 0; ticks--) {
		if ((pad & KPORT_PAD_2) != 0) {
			if (sBrake < BRAKE_START) {
				sBrake = BRAKE_START;
			}
			else if (sBrake < BRAKE_MAX) {
				sBrake++;
			}
		}
		else {
			sBrake = (sBrake > BRAKE_RELEASE) ? (sBrake - BRAKE_RELEASE) : 0;
		}

		if (((pad & KPORT_PAD_1) != 0) && (sBrake == 0)) {
			sSpeed += POWER - sSpeed / (SPEED_MAX / POWER);
		}
		sSpeed -= sBrake + DRAG;
		if (sSpeed < 0) {
			sSpeed = 0;
		}
		sPosition += sSpeed;
	}
}
//--------------------------------------------------------------------------------------------------
// Judge
// Desc		: 止まったところに、点を付ける
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Judge(void)
{
	int gap;

	sGap = -Remain();
	gap = Abs(sGap);
	if (gap <= GAP_PERFECT) {
		sPoint = 100;
	}
	else if (gap <= GAP_GREAT) {
		sPoint = 80;
	}
	else if (gap <= GAP_GOOD) {
		sPoint = 50;
	}
	else if (gap <= GAP_MAX) {
		sPoint = 20;
	}
	else {
		sPoint = 0;
	}
	sTimePoint = ((sPoint > 0) && (sLimit > 0)) ? (sLimit / TICK_SECOND * SCORE_TIME) : 0;
	sScore += sPoint + sTimePoint;
	if (sScore > sHigh) {
		sHigh = sScore;
	}
	soundPlay((sPoint >= 50) ? SOUND_GOOD : SOUND_BAD);
	ChangeScene(SCENE_JUDGE);
}
//--------------------------------------------------------------------------------------------------
// Effect
// Desc		: 煙と音を、走り方に合わせる
// Param	: 押しているボタン
//			: 進める時間（tick）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Effect(int pad, int ticks)
{
	int isPower;
	int chuff;
	int x;

	isPower = ((pad & KPORT_PAD_1) != 0) && (sBrake == 0);
	x = sPosition >> POSITION_BITS;

	// 力を入れているときは黒い煙、そうでないときは白い蒸気
	smokeUpdate(ticks);
	sSmokeTick += ticks;
	if (sSmokeTick >= ((sSpeed > 0) ? SMOKE_STEP : STEAM_STEP)) {
		sSmokeTick = 0;
		smokeAdd(x + LOCO_CHIMNEY_X, LOCO_CHIMNEY_Y, 0, isPower ? PUFF_DARK : PUFF_WHITE);
	}

	chuff = x / (LOCO_WHEEL_LENGTH / CHUFF_COUNT);
	if (chuff != sChuff) {
		sChuff = chuff;
		soundChuff(isPower ? 30 : 16);
	}
	soundBrake(((sBrake > 0) && (sSpeed > 0)) ? (8 + sBrake / 4) : 0);
	soundWhistle((pad & KPORT_PAD_3) != 0);
}
//--------------------------------------------------------------------------------------------------
// MoveCamera
// Desc		: カメラを動かす。方向キーで自由に回して、IV で、決まった3つの向きを切り替える
// Param	: 押しているボタン
//			: 押した瞬間のボタン
//			: 進める時間（tick）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MoveCamera(int pad, int trigger, int ticks)
{
	const CAMERA *to;
	int turn;

	if ((trigger & KPORT_PAD_4) != 0) {
		sCameraNo = (sCameraNo + 1) % CAMERA_COUNT;
		sIsCameraMoving = 1;
	}
	if ((pad & (KPORT_PAD_LEFT | KPORT_PAD_RIGHT | KPORT_PAD_UP | KPORT_PAD_DOWN)) != 0) {
		sIsCameraMoving = 0;
	}
	if ((pad & KPORT_PAD_LEFT) != 0) {
		sCamera.yaw -= ticks;
	}
	if ((pad & KPORT_PAD_RIGHT) != 0) {
		sCamera.yaw += ticks;
	}
	if (((pad & KPORT_PAD_UP) != 0) && (sCamera.pitch < PITCH_MAX)) {
		sCamera.pitch++;
	}
	if (((pad & KPORT_PAD_DOWN) != 0) && (sCamera.pitch > PITCH_MIN)) {
		sCamera.pitch--;
	}

	if (sIsCameraMoving) {
		to = &sCameras[sCameraNo];
		turn = (to->yaw - sCamera.yaw) & (ANGLE_ONE - 1);		// 近いほうへ回る
		if (turn > ANGLE_ONE / 2) {
			turn -= ANGLE_ONE;
		}
		if ((Abs(turn) < (1 << CAMERA_SPEED)) && (Abs(to->distance - sCamera.distance) < (1 << CAMERA_SPEED))) {
			sCamera = *to;
			sIsCameraMoving = 0;
			return;
		}
		sCamera.yaw += (turn >> CAMERA_SPEED) + ((turn > 0) ? 1 : 0);
		sCamera.pitch += (to->pitch > sCamera.pitch) - (to->pitch < sCamera.pitch);
		sCamera.x += (to->x - sCamera.x) >> CAMERA_SPEED;
		sCamera.y += (to->y - sCamera.y) >> CAMERA_SPEED;
		sCamera.distance += (to->distance - sCamera.distance) >> CAMERA_SPEED;
	}
}
//--------------------------------------------------------------------------------------------------
// DrawText
// Desc		: 字を書く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawText(void)
{
	static char station[] = "ST 1/5";
	static char time[] = "TIME 00";
	static char score[] = "SCORE 000";
	static char speed[] = "000 KM/H";
	static char remain[] = "STOP 0000 M";
	static char gap[] = "+00.00 M";
	static char point[] = "+000";
	static char timePoint[] = "TIME +00";
	static char high[] = "HI-SCORE 000";
	static char rank[] = "RANK S";
	const char *text;
	int value;

	if (sScene == SCENE_TITLE) {
		spriteText(CENTER(3, 5), 24, "C62", TEXT_WHITE, 5);
		spriteText(CENTER(18, 1), 72, "STOP AT 5 STATIONS", TEXT_YELLOW, 1);
		if ((sSceneTick & 32) == 0) {
			spriteText(CENTER(15, 1), 176, "PUSH RUN BUTTON", TEXT_WHITE, 1);
		}
		spriteText(CENTER(28, 1), 200, "I:POWER II:BRAKE III:WHISTLE", TEXT_WHITE, 1);
		PutNumber(high + 9, sHigh, 3);
		spriteText(CENTER(12, 1), 216, high, TEXT_YELLOW, 1);
		return;
	}
	if (sScene == SCENE_RESULT) {
		spriteText(CENTER(6, 2), 24, "FINISH", TEXT_WHITE, 2);
		PutNumber(score + 6, sScore, 3);
		spriteText(CENTER(9, 2), 56, score, TEXT_YELLOW, 2);
		rank[5] = (sScore >= SCORE_RANK_S) ? 'S' : (sScore >= SCORE_RANK_A) ? 'A' : (sScore >= SCORE_RANK_B) ? 'B' : 'C';
		spriteText(CENTER(6, 3), 88, rank, TEXT_WHITE, 3);
		PutNumber(high + 9, sHigh, 3);
		spriteText(CENTER(12, 1), 200, high, TEXT_WHITE, 1);
		return;
	}

	station[3] = '0' + sStation;
	spriteText(16, 12, station, TEXT_WHITE, 1);
	value = (sLimit > 0) ? ((sLimit + TICK_SECOND - 1) / TICK_SECOND) : 0;
	PutNumber(time + 5, value, 2);
	spriteText(CENTER(7, 1), 12, time, (value <= 10) ? TEXT_YELLOW : TEXT_WHITE, 1);
	PutNumber(score + 6, sScore, 3);
	spriteText(168, 12, score, TEXT_WHITE, 1);
	PutNumber(speed, SPEED_KMH(sSpeed), 3);
	spriteText(16, 216, speed, TEXT_WHITE, 1);

	if (sScene == SCENE_RUN) {
		value = Remain();
		PutNumber(remain + 5, Abs(value) / METER, 4);
		remain[4] = (value < 0) ? '-' : ' ';
		spriteText(152, 216, remain, (Abs(value) < 100 * METER) ? TEXT_YELLOW : TEXT_WHITE, 1);
		if ((sSpeed == 0) && (sSceneTick < TICK_SECOND * 2)) {
			spriteText(CENTER(3, 3), 56, "GO!", TEXT_YELLOW, 3);
		}
		else if ((sSpeed == 0) && (value > GAP_MAX)) {
			spriteText(CENTER(10, 1), 64, "MOVE AHEAD", TEXT_YELLOW, 1);
		}
		return;
	}

	// 止まったところの点
	text = (sPoint == 100) ? "PERFECT!" : (sPoint == 80) ? " GREAT! " : (sPoint == 50) ? "  GOOD  " : (sPoint == 20) ? "  BAD   " : "OVERRUN!";
	spriteText(CENTER(8, 3), 40, text, (sPoint >= 80) ? TEXT_YELLOW : TEXT_WHITE, 3);
	if (sPoint > 0) {
		value = Abs(sGap) * 100 / METER;
		gap[0] = (sGap < 0) ? '-' : '+';
		PutNumber(gap + 1, value / 100, 2);
		PutNumber(gap + 4, value % 100, 2);
		spriteText(CENTER(8, 1), 72, gap, TEXT_WHITE, 1);
		PutNumber(point + 1, sPoint, 3);
		spriteText(CENTER(4, 2), 88, point, TEXT_WHITE, 2);
		PutNumber(timePoint + 6, sTimePoint, 2);
		spriteText(CENTER(8, 1), 108, timePoint, TEXT_WHITE, 1);
	}
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: 入り口。戻ると、起動コードの exit で終わる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void main(void)
{
	int origin;
	int wheel;
	int last;
	int now;
	int ticks;
	int pad;

	viewInit();
	modelInit();
	locoInit();
	worldInit();
	padInit();
	soundInit();
	tickInit();

	sHigh = 0;
	sCameraNo = 0;
	sCamera = sCameras[0];
	sIsCameraMoving = 0;
	sSmokeTick = 0;
	sChuff = 0;
	StartGame();
	ChangeScene(SCENE_TITLE);
	last = tickGet();
	do {
		// 前の1枚からの時間。この分だけ、ゲームを進める
		do {
			now = tickGet();
		} while (now == last);
		ticks = now - last;
		last = now;
		if (ticks > TICKS_MAX) {
			ticks = TICKS_MAX;
		}
		sSceneTick += ticks;
		padUpdate();
		pad = padNow();

		switch (sScene) {
		case SCENE_TITLE:
		case SCENE_RESULT:
			pad &= ~(KPORT_PAD_1 | KPORT_PAD_2);
			sCamera.yaw += (sSceneTick >> 2) - ((sSceneTick - ticks) >> 2);		// ゆっくり、まわりを回る
			if ((padTrigger() & KPORT_PAD_RUN) != 0) {
				if (sScene == SCENE_RESULT) {
					StartGame();
				}
				sCameraNo = 0;
				sIsCameraMoving = 1;
				soundPlay(SOUND_START);
				StartRun();
			}
			break;

		case SCENE_RUN:
			sLimit -= ticks;
			Drive(pad, ticks);
			if (Remain() < -GAP_MAX) {
				Judge();
			}
			else if ((sSpeed == 0) && (Remain() <= GAP_MAX)) {
				Judge();
			}
			break;

		default:
			// 点を見せている間。行き過ぎたときは、走ったまま次へ向かう
			if (sPoint > 0) {
				pad &= ~(KPORT_PAD_1 | KPORT_PAD_2);
			}
			Drive(pad, ticks);
			if (sSceneTick >= JUDGE_TICKS) {
				if (sStation >= WORLD_STOP_COUNT) {
					soundPlay(SOUND_END);
					sSpeed = 0;
					ChangeScene(SCENE_RESULT);
				}
				else {
					sStation++;
					StartRun();
				}
			}
			break;
		}
		Effect(pad, ticks);
		MoveCamera(pad, padTrigger(), ticks);

		// 機関車を、いつも画面の X = 0 に置いて、景色のほうを動かす。数が大きくならず、細かく計算できる
		origin = sPosition >> POSITION_BITS;
		wheel = (origin % LOCO_WHEEL_LENGTH) * (ANGLE_ONE * LOCO_WHEEL_ONE) / LOCO_WHEEL_LENGTH;
		viewCamera(sCamera.x, sCamera.y, sCamera.yaw, sCamera.pitch, sCamera.distance);
		worldDraw(origin);
		locoDraw(0, wheel);
		smokeDraw(origin);
		DrawText();
		viewUpdate();
	} while ((padTrigger() & KPORT_PAD_SELECT) == 0);

	tickExit();
	soundExit();
	viewExit();
}
