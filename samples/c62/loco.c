//--------------------------------------------------------------------------------------------------
// File		: loco.c
// Desc		: C62 形の蒸気機関車
//			: 前が +X、線路の上の面が Y = 0。長さは、本物の寸法をもとにした、だいたいの値（cm）
//			: 動かない車体と、回る車輪と、動くロッドを、別々の形にして、動かし方を変えて描く
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "loco.h"
#include "model.h"
#include "view.h"

// 動輪
#define	DRIVE_COUNT			(3)
#define	DRIVE_RADIUS		(CM(88))
#define	DRIVE_SIDES			(12)
#define	CRANK_RADIUS		(CM(33))	// ロッドが付いているところの、中心からの距離
#define	MAIN_ROD_LENGTH		(CM(300))
#define	CROSSHEAD_BASE		(1)			// 主連棒が付く動輪（真ん中）

// 先輪、従輪、炭水車の車輪
#define	SMALL_COUNT			(8)
#define	SMALL_RADIUS		(CM(43))
#define	SMALL_SIDES			(8)

// 車輪の、左右の位置
#define	WHEEL_OUT			(CM(76))
#define	SIDE_ROD_Z			(CM(92))
#define	MAIN_ROD_Z			(CM(106))

#define	RIGHT_ANGLE			(ANGLE_ONE / 4)

// 左右。車輪とロッドは、左右を別々に描く
#define	SIDE_RIGHT			(0)
#define	SIDE_LEFT			(1)
#define	SIDE_COUNT			(2)
#define	SIDE_HIDE			(CM(600))	// 視点がこれより横にあるときは、向こう側の車輪を描かない（ほとんど隠れている）
#define	BOILER_SIDES		(12)
#define	BOILER_ANGLE		(96)		// 帯は、上から左右にここまで。下は、ほかの物に隠れて見えない

static const int sDriveX[DRIVE_COUNT] = { CM(470), CM(285), CM(100) };
static const int sSmallX[SMALL_COUNT] = { CM(885), CM(665), CM(-125), CM(-290), CM(-575), CM(-720), CM(-865), CM(-1010) };

static MODEL sBody;
static MODEL sFront;
static MODEL sBack;
static MODEL sSide[SIDE_COUNT];
static MODEL sDrive[SIDE_COUNT];
static MODEL sSmall[SIDE_COUNT];
static MODEL sSideRod;
static MODEL sMainRod;
static MODEL sPiston;

static void MakeBody(void);
static void MakeFront(void);
static void MakeBack(void);
static void SideBox(int side, int x0, int x1, int y0, int y1, int z);
static void MakeSide(int side);
static void MakeDrive(int side);
static void MakeSmall(int side);
static void MakeRods(void);
static void DrawSide(int x, int wheel, int side);

//--------------------------------------------------------------------------------------------------
// MakeBody
// Desc		: 車体の、どこからでも見えるところ。ボイラー、煙突、運転室など
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeBody(void)
{
	int i;

	// ボイラーと煙室。軸の高さは 2.55m
	modelColor(COLOR_BLACK);
	modelTube(AXIS_X, CM(730), CM(955), CM(255), 0, CM(99), CM(99), -BOILER_ANGLE, BOILER_ANGLE, BOILER_SIDES * 3 / 4);
	modelTube(AXIS_X, CM(-190), CM(730), CM(255), 0, CM(98), CM(92), -BOILER_ANGLE, BOILER_ANGLE, BOILER_SIDES * 3 / 4);
	// 煙突と、ボイラーの上のこぶ（蒸気だめと砂箱）
	modelTube(AXIS_Y, CM(340), CM(398), 0, CM(835), CM(36), CM(31), 0, ANGLE_ONE, 6);
	modelTube(AXIS_X, CM(400), CM(640), CM(335), 0, CM(56), CM(56), -RIGHT_ANGLE, RIGHT_ANGLE, 6);
	// 火室、前の台
	modelBox(CM(-200), CM(80), CM(110), CM(230), CM(-85), CM(85), FACE_Z0 | FACE_Z1);
	modelBox(CM(880), CM(1035), CM(85), CM(122), CM(-125), CM(125), FACE_Y1 | FACE_Z0 | FACE_Z1);
	// 運転室。屋根はかまぼこ形
	modelBox(CM(-415), CM(-190), CM(150), CM(345), CM(-140), CM(140), FACE_Z0 | FACE_Z1);
	modelTube(AXIS_X, CM(-450), CM(-180), CM(215), 0, CM(192), CM(192), -34, 34, 6);
	// 除煙板。1ドットより細い面は、とぎれて点々に見えるので、厚みの面は作らない
	for (i = -1; i <= 1; i += 2) {
		modelBox(CM(710), CM(955), CM(180), CM(345), CM(137) * i - CM(3), CM(137) * i + CM(3), FACE_Z0 | FACE_Z1);
	}
	modelBox(CM(925), CM(945), CM(340), CM(356), CM(-8), CM(8), FACE_Z0 | FACE_Z1);
	modelTube(AXIS_X, CM(915), CM(958), CM(368), 0, CM(17), CM(20), 0, ANGLE_ONE, 6);

	modelColor(COLOR_IRON);
	modelBox(CM(-430), CM(985), CM(75), CM(112), CM(-48), CM(48), FACE_Z0 | FACE_Z1);

	// ボイラーの帯
	modelColor(COLOR_BRASS);
	modelTube(AXIS_X, CM(718), CM(734), CM(255), 0, CM(104), CM(104), -BOILER_ANGLE, BOILER_ANGLE, BOILER_SIDES * 3 / 4);
	modelTube(AXIS_X, CM(200), CM(216), CM(255), 0, CM(101), CM(101), -BOILER_ANGLE, BOILER_ANGLE, BOILER_SIDES * 3 / 4);

	// 炭水車
	modelColor(COLOR_BLACK);
	modelBox(CM(-1065), CM(-470), CM(120), CM(305), CM(-140), CM(140), FACE_Y1 | FACE_Z0 | FACE_Z1);
	modelBox(CM(-790), CM(-470), CM(305), CM(345), CM(-140), CM(-132), FACE_Z0 | FACE_Z1);
	modelBox(CM(-790), CM(-470), CM(305), CM(345), CM(132), CM(140), FACE_Z0 | FACE_Z1);
	modelBox(CM(-798), CM(-790), CM(305), CM(345), CM(-140), CM(140), FACE_X0 | FACE_X1);
	modelColor(COLOR_COAL);
	modelTube(AXIS_X, CM(-790), CM(-480), CM(250), 0, CM(145), CM(150), -42, 42, 5);
}
//--------------------------------------------------------------------------------------------------
// MakeFront
// Desc		: 前を向いた面。前からのときだけ描く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeFront(void)
{
	int i;

	modelColor(COLOR_BLACK);
	modelDisc(AXIS_X, CM(955), CM(255), 0, CM(99), 0, ANGLE_ONE, BOILER_SIDES, 0);
	modelTube(AXIS_X, CM(955), CM(972), CM(255), 0, CM(78), CM(62), 0, ANGLE_ONE, 12);
	modelDisc(AXIS_X, CM(972), CM(255), 0, CM(62), 0, ANGLE_ONE, 12, 0);
	modelDisc(AXIS_X, CM(640), CM(335), 0, CM(56), -RIGHT_ANGLE, RIGHT_ANGLE, 6, 0);
	modelBox(CM(1000), CM(1035), CM(85), CM(122), CM(-125), CM(125), FACE_X1);
	modelBox(CM(-415), CM(-190), CM(150), CM(345), CM(-140), CM(140), FACE_X1);
	modelDisc(AXIS_X, CM(-180), CM(215), 0, CM(192), -34, 34, 6, 0);
	modelColor(COLOR_IRON);
	modelTube(AXIS_X, CM(1035), CM(1072), CM(95), 0, CM(14), CM(14), 0, ANGLE_ONE, 6);
	modelDisc(AXIS_X, CM(1072), CM(95), 0, CM(14), 0, ANGLE_ONE, 6, 0);
	for (i = -1; i <= 1; i += 2) {
		modelDisc(AXIS_X, CM(835), CM(92), CM(116) * i, CM(42), 0, ANGLE_ONE, 10, 0);
		modelDisc(AXIS_X, CM(845), CM(148), CM(112) * i, CM(24), 0, ANGLE_ONE, 8, 0);
	}
	// 番号の板と、前照灯
	modelColor(COLOR_BRASS);
	modelBox(CM(972), CM(975), CM(243), CM(267), CM(-36), CM(36), FACE_X1);
	modelColor(COLOR_LAMP);
	modelDisc(AXIS_X, CM(958), CM(368), 0, CM(20), 0, ANGLE_ONE, 8, 0);
}
//--------------------------------------------------------------------------------------------------
// MakeBack
// Desc		: 後ろを向いた面。後ろからのときだけ描く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeBack(void)
{
	modelColor(COLOR_BLACK);
	modelDisc(AXIS_X, CM(400), CM(335), 0, CM(56), -RIGHT_ANGLE, RIGHT_ANGLE, 6, 1);
	modelBox(CM(-415), CM(-190), CM(150), CM(345), CM(-140), CM(140), FACE_X0);
	modelDisc(AXIS_X, CM(-450), CM(215), 0, CM(192), -34, 34, 6, 1);
	modelBox(CM(-1065), CM(-470), CM(120), CM(305), CM(-140), CM(140), FACE_X0);
	modelColor(COLOR_COAL);
	modelDisc(AXIS_X, CM(-790), CM(250), 0, CM(145), -42, 42, 5, 1);
	modelColor(COLOR_RED);
	modelDisc(AXIS_X, CM(-1068), CM(150), CM(-115), CM(12), 0, ANGLE_ONE, 6, 1);
	modelDisc(AXIS_X, CM(-1068), CM(150), CM(115), CM(12), 0, ANGLE_ONE, 6, 1);
}
//--------------------------------------------------------------------------------------------------
// SideBox
// Desc		: 横の面に貼る、薄い板を作る。Z は、右が正、左が負
// Param	: SIDE_*
//			: X の範囲（小さいほう）
//			: （大きいほう）
//			: Y の範囲
//			: （大きいほう）
//			: Z の、中心からの距離
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SideBox(int side, int x0, int x1, int y0, int y1, int z)
{
	if (side == SIDE_RIGHT) {
		modelBox(x0, x1, y0, y1, z - CM(5), z, FACE_Z1);
	}
	else {
		modelBox(x0, x1, y0, y1, -z, CM(5) - z, FACE_Z0);
	}
}
//--------------------------------------------------------------------------------------------------
// MakeSide
// Desc		: 車体の、片側にだけ見えるところ。歩み板、シリンダー、窓、台車など
// Param	: SIDE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeSide(int side)
{
	int sign;

	sign = (side == SIDE_RIGHT) ? 1 : -1;
	// 歩み板
	modelColor(COLOR_BLACK);
	modelBox(CM(-190), CM(910), CM(172), CM(180), (side == SIDE_RIGHT) ? CM(80) : CM(-140), (side == SIDE_RIGHT) ? CM(140) : CM(-80), FACE_Y1);
	// シリンダーと、その上の弁
	modelTube(AXIS_X, CM(710), CM(835), CM(92), CM(116) * sign, CM(42), CM(42), 0, ANGLE_ONE, 10);
	modelTube(AXIS_X, CM(700), CM(845), CM(148), CM(112) * sign, CM(24), CM(24), 0, ANGLE_ONE, 6);
	modelColor(COLOR_IRON);
	modelDisc(AXIS_X, CM(710), CM(92), CM(116) * sign, CM(42), 0, ANGLE_ONE, 10, 1);
	// 白いふち
	modelColor(COLOR_WHITE);
	SideBox(side, CM(-190), CM(910), CM(171), CM(181), CM(145));
	SideBox(side, CM(-1067), CM(-470), CM(115), CM(123), CM(143));
	// 除煙板の銀の帯
	modelColor(COLOR_SILVER);
	SideBox(side, CM(730), CM(935), CM(250), CM(270), CM(145));
	// 運転室の窓と、番号の板
	modelColor(COLOR_GLASS);
	SideBox(side, CM(-300), CM(-215), CM(245), CM(320), CM(145));
	SideBox(side, CM(-395), CM(-315), CM(245), CM(320), CM(145));
	modelColor(COLOR_BRASS);
	SideBox(side, CM(-345), CM(-260), CM(198), CM(222), CM(145));
	// 炭水車の台車
	modelColor(COLOR_IRON);
	SideBox(side, CM(-750), CM(-545), CM(38), CM(62), CM(92));
	SideBox(side, CM(-1040), CM(-835), CM(38), CM(62), CM(92));
	SideBox(side, CM(-1050), CM(-430), CM(95), CM(120), CM(60));
}
//--------------------------------------------------------------------------------------------------
// MakeDrive
// Desc		: 動輪。右のクランクは、角度0 で +X の方向、左は、4分の1周ずれている
// Param	: SIDE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeDrive(int side)
{
	int face;
	int hub;
	int crank;

	face = (side == SIDE_RIGHT) ? WHEEL_OUT : -WHEEL_OUT;
	hub = (side == SIDE_RIGHT) ? CM(3) : -CM(3);
	crank = side * RIGHT_ANGLE;

	// 銀のふちと、その内側
	modelColor(COLOR_SILVER);
	modelDisc(AXIS_Z, face, 0, 0, DRIVE_RADIUS, 0, ANGLE_ONE, DRIVE_SIDES, side);
	modelColor(COLOR_IRON);
	modelDisc(AXIS_Z, face + hub, 0, 0, CM(80), 0, ANGLE_ONE, DRIVE_SIDES, side);
	// 重り。クランクの反対側
	modelColor(COLOR_BLACK);
	modelDisc(AXIS_Z, face + hub * 2, 0, 0, CM(76), crank + ANGLE_ONE / 2 - 44, crank + ANGLE_ONE / 2 + 44, 5, side);
	// 車軸
	modelColor(COLOR_SILVER);
	modelDisc(AXIS_Z, face + hub * 3, 0, 0, CM(15), 0, ANGLE_ONE, 6, side);
}
//--------------------------------------------------------------------------------------------------
// MakeSmall
// Desc		: 小さい車輪。数が多いので、横の面だけにする
// Param	: SIDE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeSmall(int side)
{
	int face;
	int hub;

	face = (side == SIDE_RIGHT) ? WHEEL_OUT : -WHEEL_OUT;
	hub = (side == SIDE_RIGHT) ? CM(3) : -CM(3);
	modelColor(COLOR_IRON);
	modelDisc(AXIS_Z, face + hub, 0, 0, CM(36), 0, ANGLE_ONE, SMALL_SIDES, side);
	modelColor(COLOR_SILVER);
	modelDisc(AXIS_Z, face, 0, 0, SMALL_RADIUS, 0, ANGLE_ONE, SMALL_SIDES, side);
	// 回っているのが分かるように、棒を1本
	if (side == SIDE_RIGHT) {
		modelBox(CM(-30), CM(30), CM(-5), CM(5), face, face + hub * 2, FACE_Z1);
	}
	else {
		modelBox(CM(-30), CM(30), CM(-5), CM(5), face + hub * 2, face, FACE_Z0);
	}
}
//--------------------------------------------------------------------------------------------------
// MakeRods
// Desc		: ロッド。どれも、Z = 0 を中心にして作り、描くときに左右へ動かす
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeRods(void)
{
	int i;

	// 連結棒。3つの動輪のピンをつなぐ。真ん中のピンが原点。前後が同じ形なので、左は、裏返して使う
	// 裏の面は見えないので、作らない
	modelBegin();
	modelColor(COLOR_SILVER);
	modelBox(CM(-185), CM(185), CM(-7), CM(7), CM(-4), CM(4), FACE_Y1 | FACE_Z1);
	for (i = -1; i <= 1; i++) {
		modelDisc(AXIS_Z, CM(7), CM(185) * i, 0, CM(14), 0, ANGLE_ONE, 6, 0);
	}
	modelEnd(&sSideRod);

	// 主連棒。動輪のピンが原点で、+X の先に、クロスヘッドが付く
	modelBegin();
	modelColor(COLOR_SILVER);
	modelBox(0, MAIN_ROD_LENGTH, CM(-9), CM(9), CM(-4), CM(4), FACE_Y1 | FACE_Z0 | FACE_Z1);
	modelDisc(AXIS_Z, CM(6), 0, 0, CM(17), 0, ANGLE_ONE, 6, 0);
	modelDisc(AXIS_Z, CM(-6), 0, 0, CM(17), 0, ANGLE_ONE, 6, 1);
	modelEnd(&sMainRod);

	// クロスヘッドとピストンの棒。主連棒の先が原点
	modelBegin();
	modelColor(COLOR_IRON);
	modelBox(CM(-22), CM(22), CM(-19), CM(19), CM(-9), CM(9), FACE_Y1 | FACE_Z0 | FACE_Z1);
	modelColor(COLOR_SILVER);
	modelTube(AXIS_X, CM(22), CM(150), 0, 0, CM(6), CM(6), 0, ANGLE_ONE, 4);
	modelEnd(&sPiston);
}
//--------------------------------------------------------------------------------------------------
// locoInit
// Desc		: 形を作って、テクスチャのメモリに置く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void locoInit(void)
{
	int side;

	modelBegin();
	MakeBody();
	modelEnd(&sBody);
	modelBegin();
	MakeFront();
	modelEnd(&sFront);
	modelBegin();
	MakeBack();
	modelEnd(&sBack);

	for (side = 0; side < SIDE_COUNT; side++) {
		modelBegin();
		MakeSide(side);
		modelEnd(&sSide[side]);

		modelBegin();
		MakeDrive(side);
		modelEnd(&sDrive[side]);

		modelBegin();
		MakeSmall(side);
		modelEnd(&sSmall[side]);
	}

	MakeRods();
}
//--------------------------------------------------------------------------------------------------
// DrawSide
// Desc		: 片側の車輪とロッドを描く。ロッドの位置は、動輪の角度から求める
// Param	: 位置（X）
//			: 動輪の角度 × LOCO_WHEEL_ONE
//			: SIDE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawSide(int x, int wheel, int side)
{
	MATRIX matrix;
	int sin;
	int cos;
	int pinX;
	int pinY;
	int rodSin;
	int rodCos;
	int angle;
	int i;

	// 前（+X）へ進むとき、右から見た車輪は、右回り（角度が減る）
	angle = -(wheel / LOCO_WHEEL_ONE);
	matrixRotateZSinCos(&matrix, mathSin(angle), mathCos(angle));
	matrix.t[1] = DRIVE_RADIUS;
	for (i = 0; i < DRIVE_COUNT; i++) {
		matrix.t[0] = x + sDriveX[i];
		viewDraw(&sDrive[side], &matrix);
	}

	// 小さい車輪は、半径が小さい分だけ速く回る
	i = -(int)(wheel * (DRIVE_RADIUS * 16 / SMALL_RADIUS) / 16 / LOCO_WHEEL_ONE);
	matrixRotateZSinCos(&matrix, mathSin(i), mathCos(i));
	matrix.t[1] = SMALL_RADIUS;
	for (i = 0; i < SMALL_COUNT; i++) {
		matrix.t[0] = x + sSmallX[i];
		viewDraw(&sSmall[side], &matrix);
	}

	// クランクのピン。左は、4分の1周ずれている
	sin = mathSin(angle + side * RIGHT_ANGLE);
	cos = mathCos(angle + side * RIGHT_ANGLE);
	pinX = x + sDriveX[CROSSHEAD_BASE] + ((CRANK_RADIUS * cos) >> ROT_BITS);
	pinY = DRIVE_RADIUS + ((CRANK_RADIUS * sin) >> ROT_BITS);

	// 連結棒は、向きを変えずに、ピンと一緒に円を描く
	matrixRotateY(&matrix, side * ANGLE_ONE / 2);
	matrix.t[0] = pinX;
	matrix.t[1] = pinY;
	matrix.t[2] = (side == SIDE_RIGHT) ? SIDE_ROD_Z : -SIDE_ROD_Z;
	viewDraw(&sSideRod, &matrix);

	// 主連棒は、反対の端が、車軸の高さで前後に動く
	rodSin = -(CRANK_RADIUS * sin) / MAIN_ROD_LENGTH;
	rodCos = mathSqrt(ROT_ONE * ROT_ONE - rodSin * rodSin);
	matrixRotateZSinCos(&matrix, rodSin, rodCos);
	matrix.t[0] = pinX;
	matrix.t[1] = pinY;
	matrix.t[2] = (side == SIDE_RIGHT) ? MAIN_ROD_Z : -MAIN_ROD_Z;
	viewDraw(&sMainRod, &matrix);

	// クロスヘッドは、傾かずに、前後にだけ動く
	matrixIdentity(&matrix);
	matrix.t[0] = pinX + ((MAIN_ROD_LENGTH * rodCos) >> ROT_BITS);
	matrix.t[1] = DRIVE_RADIUS;
	matrix.t[2] = (side == SIDE_RIGHT) ? MAIN_ROD_Z : -MAIN_ROD_Z;
	viewDraw(&sPiston, &matrix);
}
//--------------------------------------------------------------------------------------------------
// locoDraw
// Desc		: 機関車を描く。形を、見える向きごとに分けておいて、見えない向きのものは飛ばす
// Param	: 位置（X）
//			: 動輪の角度 × LOCO_WHEEL_ONE
// Return	: なし
//--------------------------------------------------------------------------------------------------
void locoDraw(int x, int wheel)
{
	MATRIX matrix;
	int eye;
	int side;

	matrixIdentity(&matrix);
	matrix.t[0] = x;
	viewDraw(&sBody, &matrix);
	eye = viewEyeX() - x;
	if (eye > LOCO_BACK) {
		viewDraw(&sFront, &matrix);
	}
	if (eye < LOCO_FRONT) {
		viewDraw(&sBack, &matrix);
	}

	eye = viewEyeZ();
	for (side = 0; side < SIDE_COUNT; side++) {
		if (((side == SIDE_RIGHT) && (eye > -SIDE_HIDE)) || ((side == SIDE_LEFT) && (eye < SIDE_HIDE))) {
			viewDraw(&sSide[side], &matrix);
			DrawSide(x, wheel, side);
		}
	}
}
