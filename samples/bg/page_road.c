//--------------------------------------------------------------------------------------------------
// File		: page_road.c
// Desc		: 3ページ目。雲の上の線路。奥へ延びる地面
//			: 地面は、KING の BG0 の回転面。1線ごとに、拡大と場所を変える。遠い線ほど、絵を縮めて、奥の方を出す
//			: 空の雲も、同じ BG0。地平線で、タイルの並びと絵を差し替えて、地面を上下逆さにしたように出す
//			: 機関車、煙、遠くの雲は、HuC6270 のスプライト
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

// KRAM（ワード）
#define	KRAM_BAT			(0x0000)			// 128 × 128
#define	KRAM_SKY_BAT		(0x4000)			// 同じ大きさ。sky.tmap を敷き詰めておく
#define	KRAM_CG				(PLANE_BANK1)
#define	KRAM_SKY_CG			(PLANE_BANK1 + 0x8000)
#define	MAP_SIZE			(128)
#define	SKY_SIZE			(32)

// 画面
#define	LINE_COUNT			(240)
#define	HORIZON				(72)				// 水平に飛んでいるときの地平線
#define	PITCH_MAX			(22)				// 上がり下がりで、地平線が動く幅
#define	CENTER_X			(128)
#define	FOCUS				(160)				// 目から画面までの遠さ（ドット）

// 地面の上の長さは、地面の絵の1ドットが1
#define	WORLD_MASK			(1023)
#define	EYE_HEIGHT			(92)				// 目の高さ。機関車の絵は、この高さから見て描いてある
#define	LIFT_MAX			(150)				// ここまで上がれる
#define	LIFT_OFF			(20)				// 線路を外れたときの、浮く高さ
#define	CEILING				(112)				// 目から、上の雲まで。上がると近づく
#define	CEILING_LIFT		(3)					// 上がった高さの、何分の1だけ近づくか
#define	EYE_BACK			(163)				// 目から、機関車の真ん中まで

// かすみ。遠いほど、上の色に近いパレットに替える
#define	FOG_COUNT			(16)
#define	FOG_COLORS			(16)
#define	FOG_NEAR			(5325)				// ここから、かすみ始める（1ドットが地面の何ドットか。4096 が 1）
#define	FOG_STEP			(1502)				// 1段ごとに、これだけ遠い
#define	FAR_SCALE			(28672)				// これより遠いところは、もう真っ白なので、何も出さない

// 空のかすみ。パレットの空きが少ないので、9段。地平線に近い線ほど、白くする
#define	SKY_FOG_COUNT		(9)
#define	SKY_FOG_TOP			(58)				// 地平線から、これより上の線は、かすまない
#define	SKY_FOG_STEP		(5)					// 1段ぶんの線の数
#define	FOG_COLOR			(0xF388)

// 走り方。速さは、1ドットを 256 とする。角度は、1周の 1024 を、さらに 16 に分けたもの
#define	ONE					(256)
#define	SPEED_MIN			(0)
#define	SPEED_MAX			(6 * ONE)
#define	SPEED_START			(3 * ONE)
#define	SPEED_STEP			(8)
#define	TURN_MAX			(260)
#define	TURN_PAD			(150)
#define	TURN_LEAN			(40)				// これより速く曲がっているときは、車体を傾ける
#define	LOOK_AHEAD			(26)				// 線路の上の、これだけ先を目指す
#define	RAIL_NEAR			(20)				// 線路に乗っているとみなす遠さ

// スプライト。番号は、train.ssg の 16x16 の並び
#define	SPRITE_MAX			(64)
#define	SPRITE_LEFT			(32)
#define	SPRITE_TOP			(64)
#define	SIZE_32X32			(0x1100)
#define	SIZE_32X64			(0x3100)
#define	PICTURE_WORDS		(0x3000)			// 使うのは、128x128 の3面
#define	PICTURE_TRAIN		(0)					// 64 × 96。まっすぐ、右、左
#define	PICTURE_PUFF		(12)				// 32 × 32。小さい順に4つ
#define	PICTURE_SHADOW		(96)				// 64 × 32
#define	PICTURE_CLOUD		(128)				// 128 × 64。2つ
#define	PALETTE_TRAIN		(0)
#define	PALETTE_CLOUD		(1)

#define	TRAIN_X				(CENTER_X - 32)
#define	TRAIN_Y				(102)
#define	CHIMNEY_Y			(106)

#define	PUFF_COUNT			(6)
#define	PUFF_LIFE			(36)
#define	PUFF_INTERVAL		(6)
typedef struct _PUFF {
	int age;						// PUFF_LIFE 以上なら、ない
	int x;							// /16 ドット
	int y;
	int turn;						// 出たときの曲がり方。カーブでは、煙が外へ流れる
} PUFF;

#define	CLOUD_COUNT			(3)
static const short sClouds[CLOUD_COUNT] = { 60, 400, 740 };		// 見える向き

static const short sSkyPalettes[SKY_FOG_COUNT] = { 336, 352, 368, 416, 432, 448, 464, 480, 496 };

// 線路の真ん中。走る順。つながって、輪になっている
#define	POINT_COUNT			(172)
static const short sPoints[POINT_COUNT][2] = {
	{ 192, 256 }, { 194, 239 }, { 201, 224 }, { 211, 211 }, { 224, 201 }, { 239, 194 }, { 256, 192 }, { 272, 192 },
	{ 288, 192 }, { 304, 192 }, { 320, 192 }, { 336, 192 }, { 352, 192 }, { 368, 192 }, { 384, 192 }, { 400, 192 },
	{ 416, 192 }, { 432, 192 }, { 448, 192 }, { 464, 192 }, { 480, 192 }, { 496, 192 }, { 512, 192 }, { 528, 192 },
	{ 544, 192 }, { 560, 192 }, { 576, 192 }, { 592, 192 }, { 608, 192 }, { 624, 192 }, { 640, 192 }, { 656, 192 },
	{ 672, 192 }, { 688, 192 }, { 704, 192 }, { 720, 192 }, { 736, 192 }, { 752, 192 }, { 768, 192 }, { 785, 194 },
	{ 800, 201 }, { 813, 211 }, { 823, 224 }, { 830, 239 }, { 832, 256 }, { 832, 272 }, { 832, 288 }, { 832, 304 },
	{ 832, 320 }, { 832, 336 }, { 832, 352 }, { 832, 368 }, { 832, 384 }, { 830, 401 }, { 823, 416 }, { 813, 429 },
	{ 800, 439 }, { 785, 446 }, { 768, 448 }, { 752, 448 }, { 736, 448 }, { 720, 448 }, { 704, 448 }, { 688, 448 },
	{ 672, 448 }, { 656, 448 }, { 640, 448 }, { 623, 450 }, { 608, 457 }, { 595, 467 }, { 585, 480 }, { 578, 495 },
	{ 576, 512 }, { 576, 528 }, { 576, 544 }, { 576, 560 }, { 576, 576 }, { 576, 592 }, { 576, 608 }, { 576, 624 },
	{ 576, 640 }, { 578, 657 }, { 585, 672 }, { 595, 685 }, { 608, 695 }, { 623, 702 }, { 640, 704 }, { 656, 704 },
	{ 672, 704 }, { 688, 704 }, { 704, 704 }, { 720, 704 }, { 736, 704 }, { 752, 704 }, { 768, 704 }, { 785, 706 },
	{ 800, 713 }, { 813, 723 }, { 823, 736 }, { 830, 751 }, { 832, 768 }, { 830, 785 }, { 823, 800 }, { 813, 813 },
	{ 800, 823 }, { 785, 830 }, { 768, 832 }, { 752, 832 }, { 736, 832 }, { 720, 832 }, { 704, 832 }, { 688, 832 },
	{ 672, 832 }, { 656, 832 }, { 640, 832 }, { 624, 832 }, { 608, 832 }, { 592, 832 }, { 576, 832 }, { 560, 832 },
	{ 544, 832 }, { 528, 832 }, { 512, 832 }, { 496, 832 }, { 480, 832 }, { 464, 832 }, { 448, 832 }, { 432, 832 },
	{ 416, 832 }, { 400, 832 }, { 384, 832 }, { 367, 830 }, { 352, 823 }, { 339, 813 }, { 329, 800 }, { 322, 785 },
	{ 320, 768 }, { 320, 752 }, { 320, 736 }, { 320, 720 }, { 320, 704 }, { 320, 688 }, { 320, 672 }, { 320, 656 },
	{ 320, 640 }, { 318, 623 }, { 311, 608 }, { 301, 595 }, { 288, 585 }, { 273, 578 }, { 256, 576 }, { 239, 574 },
	{ 224, 567 }, { 211, 557 }, { 201, 544 }, { 194, 529 }, { 192, 512 }, { 192, 496 }, { 192, 480 }, { 192, 464 },
	{ 192, 448 }, { 192, 432 }, { 192, 416 }, { 192, 400 }, { 192, 384 }, { 192, 368 }, { 192, 352 }, { 192, 336 },
	{ 192, 320 }, { 192, 304 }, { 192, 288 }, { 192, 272 },
};

static int sInverse[LINE_COUNT];		// 65536 ÷ 地平線からの線の数

static int sX;						// 機関車の場所
static int sY;
static int sHeading;				// 機関車の向き
static int sEyeHeading;				// 目の向き。少し遅れて付いていく
static int sSpeed;
static int sTurn;
static int sLift;					// 浮いている高さ（/16）
static int sPitch;					// 上がり下がりの速さ。ならしたもの（/16 線）
static int sHorizon;				// 今の地平線
static int sTarget;					// 目指している点
static int sFrame;
static PUFF sPuffs[PUFF_COUNT];
static unsigned short sSprites[SPRITE_MAX][4];
static int sSpriteCount;

static int Wrap(int difference);
static int NearestPoint(int *distance);
static void Steer(void);
static void Move(void);
static void AddPlane(int line, int scale, int sine, int cosine);
static void MakeView(void);
static void AddSprite(int x, int y, int picture, int size, int palette);
static void AddTrain(void);
static void AddPuffs(void);
static void AddClouds(void);

//--------------------------------------------------------------------------------------------------
// Wrap
// Desc		: 地面は、上下左右がつながっているので、差を、近い方の回り方にする
// Param	: 差（ドット）
// Return	: -512〜511
//--------------------------------------------------------------------------------------------------
static int Wrap(int difference)
{
	return (((difference + 512) & WORLD_MASK) - 512);
}
//--------------------------------------------------------------------------------------------------
// NearestPoint
// Desc		: 機関車に一番近い、線路の点を探す
// Param	: そこまでの遠さの出力先。縦と横の、長い方
// Return	: 点の番号
//--------------------------------------------------------------------------------------------------
static int NearestPoint(int *distance)
{
	int best;
	int nearest;
	int dx;
	int dy;
	int i;

	best = WORLD_MASK;
	nearest = 0;
	for (i = 0; i < POINT_COUNT; i++) {
		dx = Wrap(sPoints[i][0] - (sX >> 8));
		dy = Wrap(sPoints[i][1] - (sY >> 8));
		dx = (dx < 0) ? -dx : dx;
		dy = (dy < 0) ? -dy : dy;
		dx = (dx > dy) ? dx : dy;
		if (dx < best) {
			best = dx;
			nearest = i;
		}
	}
	*distance = best;
	return (nearest);
}
//--------------------------------------------------------------------------------------------------
// Steer
// Desc		: 曲がる速さを決める。十字キーを押していなければ、線路の先の点を目指す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Steer(void)
{
	int sine;
	int cosine;
	int side;
	int ahead;
	int want;
	int dx;
	int dy;

	if ((padNow() & KPORT_PAD_RIGHT) != 0) {
		want = TURN_PAD;
	}
	else if ((padNow() & KPORT_PAD_LEFT) != 0) {
		want = -TURN_PAD;
	}
	else {
		dx = Wrap(sPoints[sTarget][0] - (sX >> 8));
		dy = Wrap(sPoints[sTarget][1] - (sY >> 8));
		sine = sineGet(sHeading >> 4);
		cosine = cosineGet(sHeading >> 4);
		side = (dx * cosine + dy * sine) / SINE_ONE;			// 右にどれだけ
		ahead = (dx * sine - dy * cosine) / SINE_ONE;			// 前にどれだけ
		if (ahead <= 0) {
			want = (side >= 0) ? TURN_PAD : -TURN_PAD;
		}
		else {
			// その点を通る円に沿って曲がる。曲がり具合は 2 × 横 ÷ 遠さの2乗。2608 は、1ラジアンを角度の単位にしたもの
			want = (sSpeed * 2 * side / 16) * (2608 / 16) / (dx * dx + dy * dy + 1);
		}
	}
	want = (want > TURN_MAX) ? TURN_MAX : ((want < -TURN_MAX) ? -TURN_MAX : want);
	sTurn += (want - sTurn) / 3;
}
//--------------------------------------------------------------------------------------------------
// Move
// Desc		: 機関車を進める。線路を外れたら、浮く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Move(void)
{
	int distance;
	int nearest;
	int want;
	int before;
	int dx;
	int dy;

	if (((padNow() & KPORT_PAD_UP) != 0) && (sSpeed < SPEED_MAX)) {
		sSpeed += SPEED_STEP;
	}
	if (((padNow() & KPORT_PAD_DOWN) != 0) && (sSpeed > SPEED_MIN)) {
		sSpeed -= SPEED_STEP;
	}
	Steer();
	sHeading += sTurn;
	sX += sineGet(sHeading >> 4) * sSpeed / SINE_ONE;
	sY -= cosineGet(sHeading >> 4) * sSpeed / SINE_ONE;
	sX &= (WORLD_MASK << 8) | 0xFF;
	sY &= (WORLD_MASK << 8) | 0xFF;
	sEyeHeading += (sHeading - sEyeHeading) / 8;

	// 一番近い点から、LOOK_AHEAD だけ先まで進めた点を、次に目指す
	nearest = NearestPoint(&distance);
	sTarget = nearest;
	do {
		sTarget = (sTarget + 1) % POINT_COUNT;
		dx = Wrap(sPoints[sTarget][0] - sPoints[nearest][0]);
		dy = Wrap(sPoints[sTarget][1] - sPoints[nearest][1]);
	} while (dx * dx + dy * dy < LOOK_AHEAD * LOOK_AHEAD);

	want = (distance > RAIL_NEAR) ? LIFT_OFF : 0;
	if ((padNow() & KPORT_PAD_3) != 0) {
		want = LIFT_MAX;
	}
	before = sLift;
	sLift += (want * 16 - sLift) / 16;
	sLift += (sLift < want * 16) ? 1 : ((sLift > want * 16) ? -1 : 0);

	// 上がるときは機首が上を向くので、地平線は下がる
	want = (sLift - before) * 3;
	want = (want > PITCH_MAX * 16) ? (PITCH_MAX * 16) : ((want < -PITCH_MAX * 16) ? (-PITCH_MAX * 16) : want);
	sPitch += (want - sPitch) / 8;
	sHorizon = HORIZON + (sPitch >> 4);
}
//--------------------------------------------------------------------------------------------------
// AddPlane
// Desc		: 表に、1線ぶんの平らな面を足す。地面も、空の雲も、計算は同じ
// Param	: 線
//			: この線で、画面の1ドットが、絵の何ドットか（4096 が 1）
//			: 向きの sin
//			: cos
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddPlane(int line, int scale, int sine, int cosine)
{
	int depth;
	int x;
	int y;

	// この線の真ん中は、絵のどこか。目からの遠さは、scale × FOCUS（ここでは /16 ドット）
	depth = (scale * FOCUS >> 8) - EYE_BACK * 16;
	x = sX + (sine * depth >> 8);
	y = sY - (cosine * depth >> 8);

	// 右へ1ドット進むと、絵では (A, C) だけ進む
	// 縦の係数は、この線には要らないので、1ドットより細かい場所を入れるのに使う。SCROLL_Y で、かけられる数を、いつも 1 にしておく
	rasterSet(KING_BG_AFFINE_A, cosine * (scale >> 4) >> 12);
	rasterSet(KING_BG_AFFINE_B, x & 0xFF);
	rasterSet(KING_BG_AFFINE_C, sine * (scale >> 4) >> 12);
	rasterSet(KING_BG_AFFINE_D, y & 0xFF);
	x = (x >> 8) & WORLD_MASK;
	y = (y >> 8) & WORLD_MASK;
	rasterSet(KING_BG_AFFINE_X, x);
	rasterSet(KING_BG_AFFINE_Y, y);
	rasterSet(KING_BG_SCROLL_X0, x - CENTER_X);
	rasterSet(KING_BG_SCROLL_Y0, y + 1 - line);
}
//--------------------------------------------------------------------------------------------------
// MakeView
// Desc		: 次の画面の表を作る。上から、空の雲、かすみ、地面
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeView(void)
{
	int height;
	int sine;
	int cosine;
	int scale;
	int fog;
	int lastFog;
	int line;

	sine = sineGet(sEyeHeading >> 4);
	cosine = cosineGet(sEyeHeading >> 4);
	rasterBegin();

	// 空。地平線から n 線上では、目から雲までの高さ ÷ n が、1ドットに入る長さ
	height = CEILING - (sLift >> 4) / CEILING_LIFT;
	lastFog = -1;
	for (line = 0; line < sHorizon; line++) {
		scale = height * sInverse[sHorizon - line] >> 4;
		if (scale > FAR_SCALE) {
			break;
		}
		rasterLine(line);
		if (line == 0) {
			rasterSet(KING_BG_PRIORITY, KING_BG_ORDER(0, 1) | KING_BG_ROTATE);
			rasterSet(KING_BG_BAT0, PLANE_UNIT(KRAM_SKY_BAT));
			rasterSet(KING_BG_SUB_BAT0, PLANE_UNIT(KRAM_SKY_BAT));
			rasterSet(KING_BG_CG0, PLANE_UNIT(KRAM_SKY_CG));
			rasterSet(KING_BG_SUB_CG0, PLANE_UNIT(KRAM_SKY_CG));
		}
		fog = (SKY_FOG_TOP - (sHorizon - line)) / SKY_FOG_STEP;
		fog = (fog < 0) ? 0 : ((fog >= SKY_FOG_COUNT) ? (SKY_FOG_COUNT - 1) : fog);
		if (fog != lastFog) {
			lastFog = fog;
			rasterSetNt(NT_PALETTE_BASE1, NT_PALETTE_BASE(sSkyPalettes[fog], SCREEN_PALETTE_KING1));
		}
		AddPlane(line, scale, sine, cosine);
	}

	// 地平線のあたりは、何も出さない。何も出ていないところの色（パレットの0番）が、かすみの色
	// その間に、タイルの並びと絵を、地面のものに戻す
	rasterLine(line);
	rasterSet(KING_BG_PRIORITY, KING_BG_ROTATE);
	rasterSet(KING_BG_BAT0, PLANE_UNIT(KRAM_BAT));
	rasterSet(KING_BG_SUB_BAT0, PLANE_UNIT(KRAM_BAT));
	rasterSet(KING_BG_CG0, PLANE_UNIT(KRAM_CG));
	rasterSet(KING_BG_SUB_CG0, PLANE_UNIT(KRAM_CG));

	// 地面
	height = EYE_HEIGHT + (sLift >> 4);
	lastFog = -1;
	for (line = sHorizon + 1; line < LINE_COUNT; line++) {
		scale = height * sInverse[line - sHorizon] >> 4;
		if (scale > FAR_SCALE) {
			continue;
		}
		rasterLine(line);
		if (lastFog == -1) {
			rasterSet(KING_BG_PRIORITY, KING_BG_ORDER(0, 1) | KING_BG_ROTATE);
		}
		fog = (scale - FOG_NEAR) / FOG_STEP;
		fog = (fog < 0) ? 0 : ((fog >= FOG_COUNT) ? (FOG_COUNT - 1) : fog);
		if (fog != lastFog) {
			lastFog = fog;
			rasterSetNt(NT_PALETTE_BASE1, NT_PALETTE_BASE(SCREEN_PALETTE_KING + fog * FOG_COLORS, SCREEN_PALETTE_KING1));
		}
		AddPlane(line, scale, sine, cosine);
	}
	rasterEnd();
}
//--------------------------------------------------------------------------------------------------
// AddSprite
// Desc		: スプライトを1枚足す。先に足したものが手前。画面の外のものは、足さない
// Param	: 画面の X（左の端）
//			: 画面の Y（上の端）
//			: 絵の番号
//			: 大きさ（SIZE_*）
//			: パレット
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddSprite(int x, int y, int picture, int size, int palette)
{
	unsigned short *sprite;

	if ((sSpriteCount >= SPRITE_MAX) || (x <= -32) || (x >= 256) || (y <= -64) || (y >= LINE_COUNT)) {
		return;
	}
	sprite = sSprites[sSpriteCount++];
	sprite[0] = y + SPRITE_TOP;
	sprite[1] = x + SPRITE_LEFT;
	sprite[2] = (SCREEN_VRAM_SPRITE >> 5) + picture * 2;
	sprite[3] = size | (SCREEN_SPRITE_PALETTE + palette);			// SPBG を立てないので、字より奥
}
//--------------------------------------------------------------------------------------------------
// AddTrain
// Desc		: 機関車と影。目が一緒に上がるので、機関車は動かず、影だけが下へ離れる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddTrain(void)
{
	int picture;
	int y;

	picture = PICTURE_TRAIN + ((sTurn > TURN_LEAN) ? 32 : ((sTurn < -TURN_LEAN) ? 64 : 0));
	y = TRAIN_Y + ((sLift >= 16) ? (sineGet(sFrame * 12) * 2 / SINE_ONE) : 0);
	AddSprite(TRAIN_X, y, picture, SIZE_32X64, PALETTE_TRAIN);
	AddSprite(TRAIN_X + 32, y, picture + 16, SIZE_32X64, PALETTE_TRAIN);
	AddSprite(TRAIN_X, y + 64, picture + 8, SIZE_32X32, PALETTE_TRAIN);
	AddSprite(TRAIN_X + 32, y + 64, picture + 24, SIZE_32X32, PALETTE_TRAIN);
	if (sLift >= 32) {
		y = sHorizon + (EYE_HEIGHT + (sLift >> 4)) * FOCUS / EYE_BACK - 16;
		AddSprite(CENTER_X - 32, y, PICTURE_SHADOW, SIZE_32X32, PALETTE_CLOUD);
		AddSprite(CENTER_X, y, PICTURE_SHADOW + 16, SIZE_32X32, PALETTE_CLOUD);
	}
}
//--------------------------------------------------------------------------------------------------
// AddPuffs
// Desc		: 煙。目の方へ流れてくるので、だんだん大きくする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddPuffs(void)
{
	PUFF *puff;
	int i;

	for (i = 0; i < PUFF_COUNT; i++) {
		puff = &sPuffs[i];
		if ((sFrame % (PUFF_INTERVAL * PUFF_COUNT)) == i * PUFF_INTERVAL) {
			puff->age = 0;
			puff->x = ((sTurn > TURN_LEAN) ? 6 : ((sTurn < -TURN_LEAN) ? -6 : 0)) * 16;
			puff->y = CHIMNEY_Y * 16;
			puff->turn = sTurn;
		}
		if (puff->age >= PUFF_LIFE) {
			continue;
		}
		AddSprite(CENTER_X - 16 + (puff->x >> 4), (puff->y >> 4) - 16, PICTURE_PUFF + ((puff->age * 4 / PUFF_LIFE) & 1) * 16 + ((puff->age * 4 / PUFF_LIFE) >> 1) * 32, SIZE_32X32, PALETTE_CLOUD);
		puff->x -= puff->turn * puff->age >> 6;
		puff->y -= 14 + sSpeed / 64;
		puff->age++;
	}
}
//--------------------------------------------------------------------------------------------------
// AddClouds
// Desc		: 遠くの雲。向きが変わった分だけ、横に動く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddClouds(void)
{
	int x;
	int i;
	int k;

	for (i = 0; i < CLOUD_COUNT; i++) {
		x = CENTER_X - 64 + Wrap(sClouds[i] - (sEyeHeading >> 4));
		for (k = 0; k < 4; k++) {
			AddSprite(x + k * 32, sHorizon - 54, PICTURE_CLOUD + (i & 1) * 8 + (k >> 1) * 32 + (k & 1) * 16, SIZE_32X64, PALETTE_CLOUD);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// roadInit
// Desc		: 絵を送って、BG0 を 1024 × 1024 の回転面にする。端の外には、副画面で、同じ絵を敷き詰める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void roadInit(void)
{
	static const unsigned short fog = FOG_COLOR;
	int i;

	fileMapToKing(gRoadMap, KRAM_BAT, 0);
	filePictureToKing(gRoadKcg, KRAM_CG);
	for (i = 0; i < MAP_SIZE * MAP_SIZE; i += SKY_SIZE) {		// 32 マスずつ送る。縦も横も、32 マスでくり返す
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_SKY_BAT + i, 1), gSkyMap + FILE_HEAD_WORDS + (i / MAP_SIZE % SKY_SIZE) * SKY_SIZE, SKY_SIZE);
	}
	filePictureToKing(gSkyKcg, KRAM_SKY_CG);
	sup_write_vram(0, SCREEN_VRAM_SPRITE, gTrainSsg + FILE_HEAD_WORDS, PICTURE_WORDS);
	fileClut(gRoadClut, 0);
	fileClut(gRoadClut, 1);
	fileClut(gRoadClut, 2);
	fileClut(gRoadClut, 3);
	nt_write_palette(0, &fog, 1);

	planeProgramRotate();
	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_BLOCK_16COLOR));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ROTATE);
	king_write_reg(KING_BG_WRAP, 1);
	king_write_reg(KING_BG_BAT0, PLANE_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_CG0, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_SUB_BAT0, PLANE_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_SUB_CG0, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(10, 10) | KING_BG_SUB_SIZE(10, 10));

	for (i = 1; i < LINE_COUNT; i++) {
		sInverse[i] = 0x10000 / i;
	}
	for (i = 0; i < PUFF_COUNT; i++) {
		sPuffs[i].age = PUFF_LIFE;
	}
	sX = sPoints[0][0] << 8;
	sY = sPoints[0][1] << 8;
	sHeading = (SINE_TURN / 4) * 16;
	sEyeHeading = sHeading;
	sSpeed = SPEED_START;
	sTurn = 0;
	sLift = 0;
	sPitch = 0;
	sHorizon = HORIZON;
	sTarget = 1;
	sFrame = 0;
	screenSetPlanes(NT_SHOW_KING0);
}
//--------------------------------------------------------------------------------------------------
// roadUpdate
// Desc		: 走らせて、次の画面を作る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void roadUpdate(void)
{
	sFrame++;
	Move();
	MakeView();

	// 1本の線に出せるスプライトには上限がある。あふれても困らない、遠くの雲を最後にする
	sSpriteCount = 0;
	AddTrain();
	AddPuffs();
	AddClouds();
	sup_write_vram(0, SCREEN_VRAM_SAT, sSprites[0], sSpriteCount * 4);
	sup_fill_vram(0, SCREEN_VRAM_SAT + sSpriteCount * 4, 0, (SPRITE_MAX - sSpriteCount) * 4);
}
