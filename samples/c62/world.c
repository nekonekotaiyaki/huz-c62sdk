//--------------------------------------------------------------------------------------------------
// File		: world.c
// Desc		: 線路と、まわりの景色。駅、電柱、木
//			: 長い線路も、短い形を、見えるところにだけ並べて描く
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "math3d.h"
#include "model.h"
#include "view.h"
#include "world.h"

// 線路。近くは枕木まで描いて、遠くは、枕木のないものを STRETCH 倍に引き伸ばして使う
#define	TRACK_LENGTH		(CM(1200))
#define	TRACK_NEAR			(2)				// 前後に、枕木を描く数
#define	TRACK_FAR			(4)				// その先に、引き伸ばしたものを描く数
#define	STRETCH				(4)
#define	SLEEPER_STEP		(CM(100))		// 本物より少し広い。頂点を減らすため

// 駅。停止位置から後ろへ、ホームが延びる
#define	PLATFORM_LENGTH		(CM(1200))
#define	PLATFORM_COUNT		(5)
#define	PLATFORM_AHEAD		(CM(600))		// 停止位置より先に延びる長さ
#define	ROOF_FIRST			(1)				// 屋根のあるところ
#define	ROOF_LAST			(3)

// 電柱と木は、決まった間隔で、ずっと並んでいる
#define	POLE_STEP			(CM(5000))
#define	POLE_Z				(CM(-900))
#define	TREE_STEP			(CM(1800))
#define	TREE_NEAR			(CM(4500))		// 細かい形で描く範囲
#define	VIEW_BACK			(CM(7000))		// 描く範囲。後ろと前
#define	VIEW_AHEAD			(CM(20000))

static const int sStops[WORLD_STOP_COUNT + 1] = { 0, CM(30000), CM(68000), CM(100000), CM(145000), CM(185000) };

static MODEL sTrack;
static MODEL sTrackFar;
static MODEL sPlatform;
static MODEL sRoof;
static MODEL sMark;
static MODEL sPole;
static MODEL sTree;
static MODEL sTreeFar;

static void MakeTrack(void);
static void MakeStation(void);
static void MakeScenery(void);
static void Put(const MODEL *model, int x, int z, int half, int radius);
static void DrawTrackFar(MATRIX *matrix, int x);
static void DrawTrack(int origin);
static void DrawStations(int origin);
static void DrawScenery(int origin);

//--------------------------------------------------------------------------------------------------
// MakeTrack
// Desc		: 線路。砂利、枕木、レール
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeTrack(void)
{
	int half;
	int x;

	half = TRACK_LENGTH / 2;
	modelBegin();
	modelColor(COLOR_BALLAST);
	modelBox(-half - CM(3), half + CM(3), CM(-60), CM(-22), CM(-190), CM(190), FACE_Y1 | FACE_Z0 | FACE_Z1);
	modelColor(COLOR_SLEEPER);
	for (x = -half + SLEEPER_STEP / 2; x < half; x += SLEEPER_STEP) {
		modelBox(x - CM(11), x + CM(11), CM(-22), CM(-14), CM(-110), CM(110), FACE_Y1);
	}
	modelColor(COLOR_SILVER);
	modelBox(-half, half, CM(-14), 0, CM(55), CM(62), FACE_Y1);
	modelBox(-half, half, CM(-14), 0, CM(-62), CM(-55), FACE_Y1);
	modelEnd(&sTrack);

	// 遠くのレールは、とぎれて見えないように、太くする
	modelBegin();
	modelColor(COLOR_BALLAST);
	modelBox(-half - CM(3), half + CM(3), CM(-60), CM(-22), CM(-190), CM(190), FACE_Y1 | FACE_Z0 | FACE_Z1);
	modelColor(COLOR_SILVER);
	modelBox(-half, half, CM(-14), 0, CM(51), CM(66), FACE_Y1);
	modelBox(-half, half, CM(-14), 0, CM(-66), CM(-51), FACE_Y1);
	modelEnd(&sTrackFar);
}
//--------------------------------------------------------------------------------------------------
// MakeStation
// Desc		: ホームと屋根と、停止位置の目印
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeStation(void)
{
	int half;

	half = PLATFORM_LENGTH / 2;
	modelBegin();
	modelColor(COLOR_CONCRETE);
	modelBox(-half, half, CM(-60), CM(92), CM(-600), CM(-185), FACE_ALL & ~FACE_Y0);
	modelColor(COLOR_WHITE);
	modelBox(-half, half, CM(92), CM(94), CM(-255), CM(-235), FACE_Y1);
	modelEnd(&sPlatform);

	modelBegin();
	modelColor(COLOR_ROOF);
	modelBox(-half, half, CM(430), CM(465), CM(-560), CM(-215), FACE_ALL & ~FACE_Y0);
	modelColor(COLOR_IRON);
	modelBox(-half, half, CM(430), CM(465), CM(-560), CM(-215), FACE_Y0);
	modelColor(COLOR_SLEEPER);
	modelTube(AXIS_Y, CM(92), CM(430), CM(-400), 0, CM(14), CM(14), 0, ANGLE_ONE, 4);
	// 駅名の板
	modelColor(COLOR_WHITE);
	modelBox(CM(-130), CM(130), CM(250), CM(340), CM(-385), CM(-380), FACE_Z1);
	modelEnd(&sRoof);

	// 目印。線路の手前に立つ赤い板と、砂利の上の白い線
	modelBegin();
	modelColor(COLOR_WHITE);
	modelBox(CM(-15), CM(15), CM(-22), CM(-19), CM(-190), CM(-64), FACE_Y1);
	modelBox(CM(-15), CM(15), CM(-22), CM(-19), CM(64), CM(330), FACE_Y1);
	modelTube(AXIS_Y, CM(-60), CM(230), CM(300), 0, CM(7), CM(7), 0, ANGLE_ONE, 4);
	modelColor(COLOR_RED);
	modelBox(CM(-6), CM(6), CM(230), CM(330), CM(250), CM(350), FACE_ALL);
	modelColor(COLOR_WHITE);
	modelBox(CM(-9), CM(9), CM(268), CM(292), CM(262), CM(338), FACE_X0 | FACE_X1);
	modelEnd(&sMark);
}
//--------------------------------------------------------------------------------------------------
// MakeScenery
// Desc		: 電柱と木
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeScenery(void)
{
	modelBegin();
	modelColor(COLOR_SLEEPER);
	modelTube(AXIS_Y, CM(-60), CM(800), 0, 0, CM(16), CM(11), 0, ANGLE_ONE, 3);
	modelBox(CM(-8), CM(8), CM(700), CM(715), CM(-110), CM(110), FACE_X0 | FACE_X1);
	modelEnd(&sPole);

	modelBegin();
	modelColor(COLOR_GREEN);
	modelTube(AXIS_Y, CM(-60), CM(500), 0, 0, CM(210), CM(50), 0, ANGLE_ONE, 5);
	modelTube(AXIS_Y, CM(400), CM(800), 0, 0, CM(150), 0, 0, ANGLE_ONE, 5);
	modelEnd(&sTree);

	// 遠くの木は、小さくしか見えないので、簡単な形にする
	modelBegin();
	modelColor(COLOR_GREEN);
	modelTube(AXIS_Y, CM(-60), CM(780), 0, 0, CM(200), 0, 0, ANGLE_ONE, 3);
	modelEnd(&sTreeFar);
}
//--------------------------------------------------------------------------------------------------
// worldInit
// Desc		: 形を作って、テクスチャのメモリに置く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void worldInit(void)
{
	MakeTrack();
	MakeStation();
	MakeScenery();
}
//--------------------------------------------------------------------------------------------------
// worldStop
// Desc		: 停止位置を返す。機関車の一番前を、ここに合わせる
// Param	: 駅の番号
// Return	: X
//--------------------------------------------------------------------------------------------------
int worldStop(int no)
{
	return (sStops[no]);
}
//--------------------------------------------------------------------------------------------------
// Put
// Desc		: 見えるときだけ描く
// Param	: 形
//			: 場所の X
//			: Z
//			: X の方向に延びている長さの、半分
//			: 太さ（半径）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Put(const MODEL *model, int x, int z, int half, int radius)
{
	MATRIX matrix;

	if (viewIsVisible(x, 0, z, half, radius)) {
		matrixIdentity(&matrix);
		matrix.t[0] = x;
		matrix.t[2] = z;
		viewDraw(model, &matrix);
	}
}
//--------------------------------------------------------------------------------------------------
// DrawTrackFar
// Desc		: 引き伸ばした線路を、見えるときだけ描く
//			: 視点の後ろまで届くものは描けないので、そのときは、引き伸ばさずに、短いまま並べて、描けるものだけを描く
// Param	: 引き伸ばす行列。場所は、ここで入れる
//			: 場所の X
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawTrackFar(MATRIX *matrix, int x)
{
	int i;

	if (viewIsVisible(x, 0, 0, TRACK_LENGTH * STRETCH / 2, CM(190))) {
		matrix->t[0] = x;
		viewDraw(&sTrackFar, matrix);
	}
	else {
		x -= TRACK_LENGTH * (STRETCH - 1) / 2;
		for (i = 0; i < STRETCH; i++) {
			Put(&sTrackFar, x + i * TRACK_LENGTH, 0, TRACK_LENGTH / 2, CM(190));
		}
	}
}
//--------------------------------------------------------------------------------------------------
// DrawTrack
// Desc		: 線路を描く
// Param	: 画面の X = 0 にする場所
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawTrack(int origin)
{
	MATRIX matrix;
	int length;
	int first;
	int offset;
	int i;

	// 枕木の並びが、線路の決まった場所に見えるように、長さのちょうど倍数の所に置く
	first = -(origin % TRACK_LENGTH);
	for (i = -TRACK_NEAR; i <= TRACK_NEAR; i++) {
		Put(&sTrack, first + i * TRACK_LENGTH, 0, TRACK_LENGTH / 2, CM(190));
	}

	length = TRACK_LENGTH * STRETCH;
	matrixIdentity(&matrix);
	matrix.m[0][0] = ROT_ONE * STRETCH;
	for (i = 0; i < TRACK_FAR; i++) {
		offset = TRACK_NEAR * TRACK_LENGTH + (TRACK_LENGTH + length) / 2 + i * length;
		DrawTrackFar(&matrix, first + offset);
		DrawTrackFar(&matrix, first - offset);
	}
}
//--------------------------------------------------------------------------------------------------
// DrawStations
// Desc		: 近くの駅を描く
// Param	: 画面の X = 0 にする場所
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawStations(int origin)
{
	int stop;
	int x;
	int no;
	int i;

	for (no = 0; no <= WORLD_STOP_COUNT; no++) {
		stop = sStops[no] - origin;
		if ((stop < -VIEW_BACK) || (stop > VIEW_AHEAD + VIEW_BACK)) {
			continue;
		}
		for (i = 0; i < PLATFORM_COUNT; i++) {
			x = stop + PLATFORM_AHEAD - PLATFORM_LENGTH / 2 - i * PLATFORM_LENGTH;
			Put(&sPlatform, x, 0, PLATFORM_LENGTH / 2, CM(610));
			if ((i >= ROOF_FIRST) && (i <= ROOF_LAST)) {
				Put(&sRoof, x, 0, PLATFORM_LENGTH / 2, CM(730));
			}
		}
		Put(&sMark, stop, 0, 0, CM(480));
	}
}
//--------------------------------------------------------------------------------------------------
// DrawScenery
// Desc		: 電柱と木を描く。木の場所は、番号から決めるので、いつ見ても同じ
// Param	: 画面の X = 0 にする場所
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawScenery(int origin)
{
	int no;
	int x;
	int z;
	int random;

	for (no = (origin - VIEW_BACK) / POLE_STEP; no * POLE_STEP < origin + VIEW_AHEAD; no++) {
		Put(&sPole, no * POLE_STEP - origin, POLE_Z, 0, CM(820));
	}
	for (no = (origin - VIEW_BACK) / TREE_STEP; no * TREE_STEP < origin + VIEW_AHEAD; no++) {
		random = (no * 7919 + (no >> 2) * 104729) & 0xFFFF;
		z = CM(1500) + (random & 0xFF) * CM(12);
		x = no * TREE_STEP + ((random >> 8) & 0x0F) * CM(50);
		x -= origin;
		Put(((x > -TREE_NEAR) && (x < TREE_NEAR)) ? &sTree : &sTreeFar, x, ((random & 0x1000) != 0) ? (z + CM(1500)) : -z, 0, CM(820));
	}
}
//--------------------------------------------------------------------------------------------------
// worldDraw
// Desc		: 景色を描く
// Param	: 画面の X = 0 にする場所
// Return	: なし
//--------------------------------------------------------------------------------------------------
void worldDraw(int origin)
{
	DrawTrack(origin);
	DrawStations(origin);
	DrawScenery(origin);
}
