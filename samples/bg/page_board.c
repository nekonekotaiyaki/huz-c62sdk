//--------------------------------------------------------------------------------------------------
// File		: page_board.c
// Desc		: 2ページ目。迷路板
//			: 板は、KING の BG0 の回転面。回転も拡大も、チップがする。CPU は、係数を4つと中心を書くだけ
//			: 玉は、HuC6270 のスプライト。板と一緒に回った座標を、CPU が計算して置く
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "file.h"
#include "pad.h"
#include "page.h"
#include "plane.h"
#include "raster.h"
#include "screen.h"
#include "sine.h"

// KRAM（ワード）。回転面は、1ドットごとにタイルの番号と絵を読むので、BAT と CG を別のバンクに置く
#define	KRAM_BAT			(0x0000)
#define	KRAM_TABLE_BAT		(0x0400)			// 板の外（副画面）
#define	KRAM_CG				(PLANE_BANK1)

// board.kcg のタイル
#define	TILE_WALL			(0)					// つながる向きのビットで、16種類
#define	WALL_UP				(1)
#define	WALL_RIGHT			(2)
#define	WALL_DOWN			(4)
#define	WALL_LEFT			(8)
#define	TILE_FLOOR			(16)				// 2x2
#define	TILE_GOAL			(20)				// 2x2
#define	TILE_TABLE			(32)				// 4x4
#define	TABLE_SIZE			(4)

// 迷路。壁が1タイル、道が2タイルで、3タイルごとにくり返す
#define	MAP_SIZE			(32)
#define	CELL_COUNT			(10)
#define	CELL_PITCH			(3)
#define	WALL_COUNT			(CELL_COUNT * CELL_PITCH + 1)
#define	BOARD_CENTER		(WALL_COUNT * 8 / 2)

#define	SCREEN_X			(128)				// 画面の真ん中
#define	SCREEN_Y			(120)

// 位置と速さは、1ドットを 256 とする
#define	ONE					(256)
#define	BALL_RADIUS			(6 * ONE)
#define	GRAVITY				(20)
#define	SPEED_MAX			(4 * ONE)
#define	STEP_COUNT			(3)					// 1画面を、何回に分けて動かすか。壁をすり抜けないように
#define	GOAL_RADIUS			(5)					// 玉の真ん中が、ゴールからこの中（ドット）に入ったら、落ちる
#define	BOUNCE				(90)				// はね返る強さ（/256）

// 板の回る速さ（1周が 1024 の角度を、さらに 16 に分けたもの）
#define	TURN_MAX			(96)
#define	TURN_UP				(6)

// 拡大（/256）
#define	SCALE_MIN			(144)
#define	SCALE_MAX			(512)
#define	SCALE_START			(250)
#define	SCALE_STEP			(4)
#define	SCALE_TINY			(8)					// 消えるときの、一番小さい大きさ
#define	FOLLOW_START		(180)				// これより大きくすると、画面が玉を追い始める

#define	STATE_OPEN			(0)					// 板が、回りながら大きくなる
#define	STATE_PLAY			(1)
#define	STATE_CLOSE			(2)					// 回りながら小さくなる
#define	STATE_TIME			(40)

// 玉のスプライト
#define	BALL_SIZE			(32)
#define	BALL_WORDS			(256)
#define	BALL_RADIUS_MAX		(15)
#define	SPRITE_LEFT			(32)				// 画面の左上の、スプライトの座標
#define	SPRITE_TOP			(64)
#define	SPRITE_32X32		(0x1100)
#define	SPRITE_FRONT		(0x0080)

static unsigned char sWalls[MAP_SIZE][MAP_SIZE];
static unsigned char sCells[CELL_COUNT][CELL_COUNT];	// 掘ったか。あとで、入口からの遠さ
static unsigned char sStack[CELL_COUNT * CELL_COUNT];
static const signed char sMoveX[4] = { 0, 1, 0, -1 };
static const signed char sMoveY[4] = { -1, 0, 1, 0 };

static unsigned int sRandom;
static int sGoalX;					// ゴールの真ん中
static int sGoalY;
static int sBallX;
static int sBallY;
static int sSpeedX;
static int sSpeedY;
static int sAngle;					// 角度を 16 に分けたもの
static int sTurn;
static int sScale;					// 遊んでいるときの大きさ
static int sState;
static int sTime;
static int sDrawnRadius;			// スプライトに描いてある玉の大きさ

static int Random(int count);
static int Root(int value);
static int IsWall(int x, int y);
static void Dig(void);
static int FindFar(void);
static void SendMap(int goal);
static void NewMaze(void);
static void HitWalls(void);
static void MoveBall(int angle);
static void DrawBall(int radius);
static void ShowBall(int x, int y, int scale);
static void ShowBoard(int angle, int scale);

//--------------------------------------------------------------------------------------------------
// Random
// Desc		: 乱数
// Param	: いくつのうちから選ぶか
// Return	: 0〜（数 - 1）
//--------------------------------------------------------------------------------------------------
static int Random(int count)
{
	sRandom = sRandom * 1103515245 + 12345;
	return ((int)((sRandom >> 16) & 0x7FFF) % count);
}
//--------------------------------------------------------------------------------------------------
// Root
// Desc		: 平方根
// Param	: 値
// Return	: 切り捨てた値
//--------------------------------------------------------------------------------------------------
static int Root(int value)
{
	int root;
	int bit;

	root = 0;
	for (bit = 1 << 15; bit != 0; bit >>= 1) {
		if ((root + bit) * (root + bit) <= value) {
			root += bit;
		}
	}
	return (root);
}
//--------------------------------------------------------------------------------------------------
// IsWall
// Desc		: 壁のあるタイルか
// Param	: X（タイル）
//			: Y
// Return	: 壁なら 0 以外
//--------------------------------------------------------------------------------------------------
static int IsWall(int x, int y)
{
	return ((x >= 0) && (x < MAP_SIZE) && (y >= 0) && (y < MAP_SIZE) && sWalls[y][x]);
}
//--------------------------------------------------------------------------------------------------
// Dig
// Desc		: 迷路を掘る。行き止まりまで掘ったら、まだ掘れるところまで戻る。どこへも、行き方は1通りになる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Dig(void)
{
	int count;
	int cell;
	int x;
	int y;
	int nx;
	int ny;
	int direction;
	int i;

	for (y = 0; y < MAP_SIZE; y++) {
		for (x = 0; x < MAP_SIZE; x++) {
			sWalls[y][x] = (x < WALL_COUNT) && (y < WALL_COUNT) && (((x % CELL_PITCH) == 0) || ((y % CELL_PITCH) == 0));
		}
	}
	for (y = 0; y < CELL_COUNT; y++) {
		for (x = 0; x < CELL_COUNT; x++) {
			sCells[y][x] = 0;
		}
	}

	sStack[0] = 0;
	sCells[0][0] = 1;
	count = 1;
	while (count > 0) {
		cell = sStack[count - 1];
		x = cell % CELL_COUNT;
		y = cell / CELL_COUNT;
		direction = Random(4);
		for (i = 0; i < 4; i++) {
			nx = x + sMoveX[(direction + i) & 3];
			ny = y + sMoveY[(direction + i) & 3];
			if ((nx >= 0) && (nx < CELL_COUNT) && (ny >= 0) && (ny < CELL_COUNT) && (sCells[ny][nx] == 0)) {
				break;
			}
		}
		if (i == 4) {
			count--;
			continue;
		}
		// 間の壁を、道の幅だけ抜く
		if (nx != x) {
			i = ((nx > x) ? nx : x) * CELL_PITCH;
			sWalls[y * CELL_PITCH + 1][i] = 0;
			sWalls[y * CELL_PITCH + 2][i] = 0;
		}
		else {
			i = ((ny > y) ? ny : y) * CELL_PITCH;
			sWalls[i][x * CELL_PITCH + 1] = 0;
			sWalls[i][x * CELL_PITCH + 2] = 0;
		}
		sCells[ny][nx] = 1;
		sStack[count++] = ny * CELL_COUNT + nx;
	}
}
//--------------------------------------------------------------------------------------------------
// FindFar
// Desc		: 入口（左上）から、一番遠いところを探す
// Param	: なし
// Return	: 区画の番号
//--------------------------------------------------------------------------------------------------
static int FindFar(void)
{
	int first;
	int count;
	int cell;
	int x;
	int y;
	int nx;
	int ny;
	int i;

	for (i = 0; i < CELL_COUNT * CELL_COUNT; i++) {
		sCells[i / CELL_COUNT][i % CELL_COUNT] = 0;
	}
	sStack[0] = 0;
	sCells[0][0] = 1;
	first = 0;
	count = 1;
	cell = 0;
	while (first < count) {
		cell = sStack[first++];
		x = cell % CELL_COUNT;
		y = cell / CELL_COUNT;
		for (i = 0; i < 4; i++) {
			nx = x + sMoveX[i];
			ny = y + sMoveY[i];
			// 隣との間のタイルを見る。1つ目の道のタイルから、壁の方へ
			if (IsWall(x * CELL_PITCH + 1 + ((sMoveX[i] > 0) ? 2 : sMoveX[i]), y * CELL_PITCH + 1 + ((sMoveY[i] > 0) ? 2 : sMoveY[i]))) {
				continue;
			}
			if (sCells[ny][nx] == 0) {
				sCells[ny][nx] = 1;
				sStack[count++] = ny * CELL_COUNT + nx;
			}
		}
	}
	return (cell);						// 近い順に見ているので、最後のものが一番遠い
}
//--------------------------------------------------------------------------------------------------
// SendMap
// Desc		: 迷路を、タイルの番号にして送る
// Param	: ゴールの区画
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SendMap(int goal)
{
	unsigned short line[MAP_SIZE];
	int goalX;
	int goalY;
	int tile;
	int x;
	int y;

	goalX = (goal % CELL_COUNT) * CELL_PITCH + 1;
	goalY = (goal / CELL_COUNT) * CELL_PITCH + 1;
	for (y = 0; y < MAP_SIZE; y++) {
		for (x = 0; x < MAP_SIZE; x++) {
			if (IsWall(x, y)) {
				tile = TILE_WALL;
				tile += IsWall(x, y - 1) ? WALL_UP : 0;
				tile += IsWall(x + 1, y) ? WALL_RIGHT : 0;
				tile += IsWall(x, y + 1) ? WALL_DOWN : 0;
				tile += IsWall(x - 1, y) ? WALL_LEFT : 0;
			}
			else if ((x >= WALL_COUNT) || (y >= WALL_COUNT)) {
				tile = TILE_TABLE + (y % TABLE_SIZE) * TABLE_SIZE + (x % TABLE_SIZE);
			}
			else if ((x >= goalX) && (x < goalX + 2) && (y >= goalY) && (y < goalY + 2)) {
				tile = TILE_GOAL + (y - goalY) * 2 + (x - goalX);
			}
			else {
				tile = TILE_FLOOR + (y & 1) * 2 + (x & 1);
			}
			line[x] = KING_BG_TILE(0, tile);
		}
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_BAT + y * MAP_SIZE, 1), line, MAP_SIZE);
	}
	sGoalX = (goalX + 1) * 8 * ONE;
	sGoalY = (goalY + 1) * 8 * ONE;
}
//--------------------------------------------------------------------------------------------------
// NewMaze
// Desc		: 新しい迷路にして、玉を入口に置く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void NewMaze(void)
{
	Dig();
	SendMap(FindFar());
	sBallX = 2 * 8 * ONE;
	sBallY = 2 * 8 * ONE;
	sSpeedX = 0;
	sSpeedY = 0;
	sState = STATE_OPEN;
	sTime = 0;
	screenSync();
}
//--------------------------------------------------------------------------------------------------
// HitWalls
// Desc		: 壁に食い込んでいたら押し戻して、はね返す。一番近い壁から順に、2つまで（角では2つに当たる）
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void HitWalls(void)
{
	int count;
	int best;
	int bestX;
	int bestY;
	int dx;
	int dy;
	int distance;
	int left;
	int top;
	int speed;
	int x;
	int y;

	for (count = 0; count < 2; count++) {
		best = BALL_RADIUS * BALL_RADIUS;
		bestX = 0;
		bestY = 0;
		for (y = (sBallY - BALL_RADIUS) >> 11; y <= ((sBallY + BALL_RADIUS) >> 11); y++) {
			for (x = (sBallX - BALL_RADIUS) >> 11; x <= ((sBallX + BALL_RADIUS) >> 11); x++) {
				if (!IsWall(x, y)) {
					continue;
				}
				// タイルの中で、玉に一番近い点から、玉の真ん中まで
				left = x << 11;
				top = y << 11;
				dx = (sBallX < left) ? (sBallX - left) : ((sBallX > left + 8 * ONE) ? (sBallX - left - 8 * ONE) : 0);
				dy = (sBallY < top) ? (sBallY - top) : ((sBallY > top + 8 * ONE) ? (sBallY - top - 8 * ONE) : 0);
				distance = dx * dx + dy * dy;
				if ((distance != 0) && (distance < best)) {
					best = distance;
					bestX = dx;
					bestY = dy;
				}
			}
		}
		if ((bestX == 0) && (bestY == 0)) {
			return;
		}
		distance = Root(best);
		if (distance == 0) {
			return;
		}
		sBallX += bestX * (BALL_RADIUS - distance) / distance;
		sBallY += bestY * (BALL_RADIUS - distance) / distance;
		speed = (sSpeedX * bestX + sSpeedY * bestY) / distance;		// 壁から離れる向きの速さ
		if (speed < 0) {
			speed = speed * (ONE + BOUNCE) >> 8;
			sSpeedX -= speed * bestX / distance;
			sSpeedY -= speed * bestY / distance;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// MoveBall
// Desc		: 玉を1画面ぶん動かす。板から見ると、板が回る代わりに、下の向きが回る
// Param	: 板の角度
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MoveBall(int angle)
{
	int i;

	sSpeedX += sineGet(angle) * GRAVITY / SINE_ONE;
	sSpeedY += cosineGet(angle) * GRAVITY / SINE_ONE;
	sSpeedX -= sSpeedX / 64;
	sSpeedY -= sSpeedY / 64;
	sSpeedX = (sSpeedX > SPEED_MAX) ? SPEED_MAX : ((sSpeedX < -SPEED_MAX) ? -SPEED_MAX : sSpeedX);
	sSpeedY = (sSpeedY > SPEED_MAX) ? SPEED_MAX : ((sSpeedY < -SPEED_MAX) ? -SPEED_MAX : sSpeedY);
	for (i = 0; i < STEP_COUNT; i++) {
		sBallX += sSpeedX / STEP_COUNT;
		sBallY += sSpeedY / STEP_COUNT;
		HitWalls();
	}
}
//--------------------------------------------------------------------------------------------------
// DrawBall
// Desc		: 玉の絵を、計算で描いて送る。スプライトは拡大できないので、大きさが変わるたびに描き直す
// Param	: 半径（ドット）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawBall(int radius)
{
	unsigned short pattern[BALL_WORDS];
	unsigned short *cell;
	unsigned short bit;
	int size;
	int dx;
	int dy;
	int light;
	int plane;
	int x;
	int y;

	for (x = 0; x < BALL_WORDS; x++) {
		pattern[x] = 0;
	}
	size = (radius * 2 + 1) * (radius * 2 + 1);
	for (y = 0; y < BALL_SIZE; y++) {
		for (x = 0; x < BALL_SIZE; x++) {
			dx = x * 2 - (BALL_SIZE - 1);
			dy = y * 2 - (BALL_SIZE - 1);
			if (dx * dx + dy * dy > size) {
				continue;
			}
			// 左上に光の当たった玉。光の点から離れるほど暗くする
			dx += radius * 3 / 4;
			dy += radius * 3 / 4;
			light = 15 - (dx * dx + dy * dy) * 6 / size;
			light = (light < 1) ? 1 : light;

			// 32x32 は、16x16 の4つ。その中は、色の番号のビットごとに 16 ワード
			cell = pattern + ((y >> 4) * 2 + (x >> 4)) * 64 + (y & 15);
			bit = 0x8000 >> (x & 15);
			for (plane = 0; plane < 4; plane++) {
				if (((light >> plane) & 1) != 0) {
					cell[plane * 16] |= bit;
				}
			}
		}
	}
	sup_write_vram(0, SCREEN_VRAM_SPRITE, pattern, BALL_WORDS);
	sDrawnRadius = radius;
}
//--------------------------------------------------------------------------------------------------
// ShowBall
// Desc		: 玉を置く
// Param	: 画面の X（ドット）
//			: 画面の Y
//			: 拡大
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowBall(int x, int y, int scale)
{
	unsigned short sprite[4];
	int radius;

	radius = (BALL_RADIUS / ONE) * scale + 128 >> 8;
	radius = (radius > BALL_RADIUS_MAX) ? BALL_RADIUS_MAX : radius;
	if (radius != sDrawnRadius) {
		DrawBall(radius);
	}
	x += SPRITE_LEFT - BALL_SIZE / 2;
	y += SPRITE_TOP - BALL_SIZE / 2;
	sprite[0] = ((x < 0) || (x > 511) || (y < 0) || (y > 511)) ? 0 : y;
	sprite[1] = ((x < 0) || (x > 511)) ? 0 : x;
	sprite[2] = SCREEN_VRAM_SPRITE >> 5;
	sprite[3] = SPRITE_FRONT | SPRITE_32X32;
	sup_write_vram(0, SCREEN_VRAM_SAT, sprite, 4);
}
//--------------------------------------------------------------------------------------------------
// ShowBoard
// Desc		: 板と玉を出す
// Param	: 角度
//			: 拡大
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void ShowBoard(int angle, int scale)
{
	int sine;
	int cosine;
	int inverse;
	int follow;
	int centerX;
	int centerY;
	int dx;
	int dy;

	// 画面の真ん中に来る、板の上の点。大きくするほど、板の真ん中から玉の方へ寄せる
	follow = scale - FOLLOW_START;
	follow = (follow < 0) ? 0 : ((follow > ONE) ? ONE : follow);
	centerX = BOARD_CENTER + (((sBallX >> 8) - BOARD_CENTER) * follow >> 8);
	centerY = BOARD_CENTER + (((sBallY >> 8) - BOARD_CENTER) * follow >> 8);

	// KING には「画面の点に、板のどこを出すか」を教える。なので、向きも拡大も逆になる
	//   板X = A × (画面X + SCROLL_X - X0) + B × (画面Y + SCROLL_Y - Y0) + X0
	//   板Y = C × (　　　　　同じ　　　　　) + D × (　　　　　同じ　　　　　) + Y0
	// X0 を centerX、SCROLL_X を centerX - SCREEN_X にすると、画面の真ん中で、かっこの中が 0 になる
	sine = sineGet(angle);
	cosine = cosineGet(angle);
	inverse = ONE * ONE / scale;
	rasterBegin();
	rasterLine(0);
	rasterSet(KING_BG_AFFINE_A, cosine * inverse / SINE_ONE);
	rasterSet(KING_BG_AFFINE_B, sine * inverse / SINE_ONE);
	rasterSet(KING_BG_AFFINE_C, -sine * inverse / SINE_ONE);
	rasterSet(KING_BG_AFFINE_D, cosine * inverse / SINE_ONE);
	rasterSet(KING_BG_AFFINE_X, centerX);
	rasterSet(KING_BG_AFFINE_Y, centerY);
	rasterSet(KING_BG_SCROLL_X0, centerX - SCREEN_X);
	rasterSet(KING_BG_SCROLL_Y0, centerY - SCREEN_Y);
	rasterEnd();

	// 玉は、その反対。板の上の点が、画面のどこに来るか
	dx = (sBallX - centerX * ONE) * scale >> 12;					// 16 倍
	dy = (sBallY - centerY * ONE) * scale >> 12;
	ShowBall(SCREEN_X + ((cosine * dx - sine * dy) / SINE_ONE + 8 >> 4), SCREEN_Y + ((sine * dx + cosine * dy) / SINE_ONE + 8 >> 4), scale);
}
//--------------------------------------------------------------------------------------------------
// boardInit
// Desc		: 絵を送って、BG0 を回転面にする。板は主画面、そのまわりの台は副画面
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void boardInit(void)
{
	// 1ドットごとに、タイルの番号と絵を1回ずつ読む。バンクを2つとも使い切るので、ほかの面は出せない
	static const unsigned short program[PLANE_PROGRAM] = {
		KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE, KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE, KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE, KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE, KING_BG_READ_BAT(0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE, KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE, KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE, KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE,
		KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE, KING_BG_READ_BLOCK(0, 0) | KING_BG_READ_ROTATE,
	};
	unsigned short table[TABLE_SIZE * TABLE_SIZE];
	int i;

	for (i = 0; i < TABLE_SIZE * TABLE_SIZE; i++) {
		table[i] = KING_BG_TILE(0, TILE_TABLE + i);
	}
	king_write_kram(KING_KRAM_ADDRESS(0, KRAM_TABLE_BAT, 1), table, TABLE_SIZE * TABLE_SIZE);
	filePictureToKing(gBoardKcg, KRAM_CG);
	fileClut(gBoardClut, 0);
	fileClut(gBoardClut, 1);

	planeProgram(program);
	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_BLOCK_16COLOR));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ORDER(0, 1) | KING_BG_ROTATE);
	king_write_reg(KING_BG_WRAP, 1);							// 板の外には、副画面を敷き詰める
	king_write_reg(KING_BG_BAT0, PLANE_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_CG0, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_SUB_BAT0, PLANE_UNIT(KRAM_TABLE_BAT));
	king_write_reg(KING_BG_SUB_CG0, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(8, 8) | KING_BG_SUB_SIZE(5, 5));

	sRandom = 1;
	sAngle = 0;
	sTurn = 0;
	sScale = SCALE_START;
	sDrawnRadius = -1;
	NewMaze();
	screenSetPlanes(NT_SHOW_KING0 | NT_SHOW_SPRITE);
}
//--------------------------------------------------------------------------------------------------
// boardUpdate
// Desc		: 板を回して、玉を転がす
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void boardUpdate(void)
{
	int scale;
	int angle;
	int dx;
	int dy;

	Random(2);							// 押すまでの時間で、次の迷路が変わる
	if ((padNow() & KPORT_PAD_RIGHT) != 0) {
		sTurn += TURN_UP;
	}
	else if ((padNow() & KPORT_PAD_LEFT) != 0) {
		sTurn -= TURN_UP;
	}
	else {
		sTurn -= sTurn / 6;
		sTurn = ((sTurn > -6) && (sTurn < 6)) ? 0 : sTurn;
	}
	sTurn = (sTurn > TURN_MAX) ? TURN_MAX : ((sTurn < -TURN_MAX) ? -TURN_MAX : sTurn);
	sAngle += sTurn;
	if (((padNow() & KPORT_PAD_UP) != 0) && (sScale < SCALE_MAX)) {
		sScale += SCALE_STEP;
	}
	if (((padNow() & KPORT_PAD_DOWN) != 0) && (sScale > SCALE_MIN)) {
		sScale -= SCALE_STEP;
	}
	if (((padTrigger() & KPORT_PAD_3) != 0) && (sState == STATE_PLAY)) {
		sState = STATE_CLOSE;
		sTime = 0;
	}

	scale = sScale;
	angle = sAngle >> 4;
	sTime++;
	if (sState == STATE_PLAY) {
		MoveBall(angle);
		dx = (sBallX - sGoalX) >> 8;
		dy = (sBallY - sGoalY) >> 8;
		if (dx * dx + dy * dy < GOAL_RADIUS * GOAL_RADIUS) {
			sState = STATE_CLOSE;
			sTime = 0;
		}
	}
	else if (sState == STATE_OPEN) {
		scale = SCALE_TINY + (sScale - SCALE_TINY) * sTime / STATE_TIME;
		angle -= (STATE_TIME - sTime) * (STATE_TIME - sTime) / 2;
		if (sTime == STATE_TIME) {
			sState = STATE_PLAY;
		}
	}
	else {
		scale = SCALE_TINY + (sScale - SCALE_TINY) * (STATE_TIME - sTime) / STATE_TIME;
		angle += sTime * sTime / 2;
		if (sTime == STATE_TIME) {
			ShowBoard(angle, scale);
			NewMaze();
			return;
		}
	}
	ShowBoard(angle, scale);
}
