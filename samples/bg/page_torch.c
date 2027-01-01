//--------------------------------------------------------------------------------------------------
// File		: page_torch.c
// Desc		: 4ページ目。松明
//			: HuC6261 にも KING にも、画面を丸く切り抜く機能はない。なので、穴の空いた影を、手前にかぶせる
//			: 影は、KING の BG0〜2 の3面。濃さの違うセロファンで、外側ほど暗くする。ダンジョンは、2個目の HuC6270
//			: 影の絵は1枚だけで、w 行目に、半分の幅が w の穴が空いている。線ごとに、どの行を出すかを選ぶと、好きな形の穴になる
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

// KRAM（ワード）。影の3面は、同じ絵を使う
#define	KRAM_BAT			(0x0000)			// 64 × 64
#define	KRAM_CG				(0x1000)

// 2個目の HuC6270 の VRAM（ワード）
#define	DUNGEON_CHIP		(1)
#define	VRAM_BAT			(0x0000)			// 64 × 64
#define	VRAM_CG				(0x1000)
#define	TILE_WORDS			(16)

#define	LINE_COUNT			(240)
#define	SCREEN_WIDTH		(256)
#define	PLANES				(NT_SHOW_KING0 | NT_SHOW_KING1 | NT_SHOW_KING2 | NT_SHOW_SPRITE)	// 最後のは、SPBG を立てたスプライト

// 影
#define	SHADE_COUNT			(3)
#define	SHADE_CENTER		(256)				// 穴の真ん中の、絵の中での X
#define	SHADE_DARK			(200)				// 絵の、これより下は、全部影
#define	HOLE_MAX			(127)				// 穴の半分の幅の上限
#define	PALETTE_SHADE(no)	(SCREEN_PALETTE_KING + (no) * 16)

// 穴の形
#define	SHAPE_CIRCLE		(0)
#define	SHAPE_DIAMOND		(1)
#define	SHAPE_KEYHOLE		(2)
#define	SHAPE_COUNT			(3)

// 灯。大きさはドット
#define	LIGHT_RADIUS		(54)
#define	POWER_MAX			(256)				// 灯を点けたり消したりするときの、大きさの割合
#define	POWER_STEP			(12)
#define	DAWN_STEP			(2)					// 猫が全部見つかったあと、明るくなっていく速さ
#define	DAWN_RADIUS			(200)				// ここまで広がったら、影をなくす
#define	DAWN_TIME			(360)				// 次の猫探しを始めるまでのフレーム数

// 字の行。字とダンジョンは、どちらも HuC6270 の BG なので、字の行だけ、影より手前にする
#define	TEXT_TOP			(8)
#define	TEXT_TOP_END		(40)
#define	TEXT_BOTTOM			(224)
#define	PRIORITY_DARK		NT_PRIORITY_SUP(1, 7, 0)		// BG（ダンジョン、人、猫）は影の奥、SPBG を立てたスプライト（目）は手前

// ダンジョン
#define	WORLD_SIZE			(512)
#define	MAP_WIDTH			(64)				// タイル
#define	TILE_FLOOR			(512)				// この番号からが、歩けるタイル
#define	TILE_MASK			(0x0FFF)
#define	CELL_SIZE			(16)

// 人。足元の真ん中が、場所。1ドットを 256 とする
#define	ONE					(256)
#define	START_X				(5)
#define	START_Y				(6)
#define	WALK_SPEED			(360)
#define	FOOT_WIDTH			(5)
#define	FOOT_HEIGHT			(4)
#define	TORCH_X				(7)					// 足元から、灯まで
#define	TORCH_Y				(-20)

// 猫
#define	CAT_COUNT			(5)
#define	CAT_TOUCH			(20)				// これより近づくと、付いてくる
#define	CAT_STEP			(11)				// 付いてくる猫の間隔。足あとの数
#define	TRAIL_COUNT			(64)				// 覚えておく足あとの数。2の何乗か
#define	SPOT_COUNT			(14)
static const unsigned char sSpots[SPOT_COUNT][2] = {			// 猫のいそうな場所（16 ドット単位）
	{ 12, 6 }, { 10, 15 }, { 11, 23 }, { 24, 5 }, { 24, 14 }, { 19, 27 }, { 27, 26 }, { 11, 7 }, { 8, 16 }, { 10, 24 }, { 22, 7 }, { 22, 16 }, { 18, 28 }, { 26, 28 },
};

// スプライト。番号は、hero.ssg の 16x16 の並び
#define	SPRITE_MAX			(16)
#define	SPRITE_LEFT			(32)
#define	SPRITE_TOP			(64)
#define	SPRITE_FRONT		(0x0080)
#define	SPRITE_FLIP_X		(0x0800)
#define	SIZE_16X16			(0x0000)
#define	SIZE_16X32			(0x1000)
#define	PICTURE_CAT			(32)				// 座っている、目を閉じている、歩く1、歩く2
#define	PICTURE_EYES		(36)				// 光る目、細めた目
#define	PALETTE_KID			(SCREEN_SPRITE_PALETTE + 0)
#define	PALETTE_CAT			(SCREEN_SPRITE_PALETTE + 1)
#define	PALETTE_FIRE		(SCREEN_SPRITE_PALETTE + 2)
static const unsigned char sKidPictures[4] = { 1, 0, 16, 0 };
static const unsigned char sFirePictures[4] = { 4, 5, 20, 21 };

// 影ごとに、穴をどれだけ大きくするか。内側の、薄い影から
static const unsigned char sRings[SHADE_COUNT] = { 0, 14, 32 };

typedef struct _CAT {
	int x;
	int y;
	int isFound;
} CAT;

typedef struct _STEP {
	short x;
	short y;
	short isLeft;
} STEP;

static unsigned char sHoles[SHADE_COUNT][LINE_COUNT];	// 線ごとの、穴の半分の幅
static CAT sCats[CAT_COUNT];
static STEP sTrail[TRAIL_COUNT];
static int sStep;					// 足あとを付けた数
static int sX;
static int sY;
static int sIsLeft;
static int sIsWalking;
static int sCameraX;
static int sCameraY;
static int sLightX;					// 画面での、灯の場所
static int sLightY;
static int sRadius;
static int sShape;
static int sIsLit;
static int sPower;
static int sFound;
static int sDawn;					// 全部見つけてからの時間。まだなら 0
static int sFrame;
static unsigned int sRandom;
static unsigned short sSprites[SPRITE_MAX][4];
static int sSpriteCount;

static int Random(int count);
static int IsFloor(int x, int y);
static int CanStand(int x, int y);
static void HideCats(void);
static void Walk(void);
static void FindCats(void);
static void Light(void);
static void MakeCircle(unsigned char *holes, int radius, int centerY);
static void MakeHoles(unsigned char *holes, int radius);
static void MakeShade(void);
static void AddSprite(int x, int y, int picture, int attribute);
static void AddCat(int no);
static void MakeSprites(void);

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
// IsFloor
// Desc		: 歩けるところか。マップのタイルの番号で見分ける
// Param	: 場所（ドット）
//			: Y
// Return	: 歩ければ 0 以外
//--------------------------------------------------------------------------------------------------
static int IsFloor(int x, int y)
{
	return ((gDungeonMap[FILE_HEAD_WORDS + (y >> 3) * MAP_WIDTH + (x >> 3)] & TILE_MASK) >= TILE_FLOOR);
}
//--------------------------------------------------------------------------------------------------
// CanStand
// Desc		: 人が立てるか。足の四隅を見る
// Param	: 足元の場所（/256 ドット）
//			: Y
// Return	: 立てれば 0 以外
//--------------------------------------------------------------------------------------------------
static int CanStand(int x, int y)
{
	x >>= 8;
	y >>= 8;
	return (IsFloor(x - FOOT_WIDTH, y - FOOT_HEIGHT) && IsFloor(x + FOOT_WIDTH, y - FOOT_HEIGHT)
		&& IsFloor(x - FOOT_WIDTH, y) && IsFloor(x + FOOT_WIDTH, y));
}
//--------------------------------------------------------------------------------------------------
// HideCats
// Desc		: 猫を隠す。同じ場所には、2匹いない
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void HideCats(void)
{
	unsigned int used;
	int spot;
	int i;

	used = 0;
	for (i = 0; i < CAT_COUNT; i++) {
		do {
			spot = Random(SPOT_COUNT);
		} while (((used >> spot) & 1) != 0);
		used |= 1 << spot;
		sCats[i].x = sSpots[spot][0] * CELL_SIZE + CELL_SIZE / 2;
		sCats[i].y = sSpots[spot][1] * CELL_SIZE + CELL_SIZE - 2;
		sCats[i].isFound = 0;
	}
	sFound = 0;
	sDawn = 0;
}
//--------------------------------------------------------------------------------------------------
// Walk
// Desc		: 人を歩かせる。横と縦を別々に試すので、壁に沿って滑る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Walk(void)
{
	STEP *step;
	int dx;
	int dy;
	int oldX;
	int oldY;

	dx = ((padNow() & KPORT_PAD_RIGHT) != 0) ? WALK_SPEED : (((padNow() & KPORT_PAD_LEFT) != 0) ? -WALK_SPEED : 0);
	dy = ((padNow() & KPORT_PAD_DOWN) != 0) ? WALK_SPEED : (((padNow() & KPORT_PAD_UP) != 0) ? -WALK_SPEED : 0);
	if ((dx != 0) && (dy != 0)) {
		dx = dx * 3 / 4;
		dy = dy * 3 / 4;
	}
	if (dx != 0) {
		sIsLeft = (dx < 0);
	}
	oldX = sX;
	oldY = sY;
	if (CanStand(sX + dx, sY)) {
		sX += dx;
	}
	if (CanStand(sX, sY + dy)) {
		sY += dy;
	}
	sIsWalking = (sX != oldX) || (sY != oldY);
	if (sIsWalking) {
		sStep++;
		step = &sTrail[sStep & (TRAIL_COUNT - 1)];
		step->x = sX >> 8;
		step->y = sY >> 8;
		step->isLeft = sIsLeft;
	}

	sCameraX = (sX >> 8) - SCREEN_WIDTH / 2;
	sCameraX = (sCameraX < 0) ? 0 : ((sCameraX > WORLD_SIZE - SCREEN_WIDTH) ? (WORLD_SIZE - SCREEN_WIDTH) : sCameraX);
	sCameraY = (sY >> 8) - LINE_COUNT / 2 - 8;
	sCameraY = (sCameraY < 0) ? 0 : ((sCameraY > WORLD_SIZE - LINE_COUNT) ? (WORLD_SIZE - LINE_COUNT) : sCameraY);
}
//--------------------------------------------------------------------------------------------------
// FindCats
// Desc		: 近くの猫を見つける。見つけた猫は、足あとをたどって付いてくる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void FindCats(void)
{
	CAT *cat;
	STEP *step;
	int dx;
	int dy;
	int i;

	for (i = 0; i < CAT_COUNT; i++) {
		cat = &sCats[i];
		if (cat->isFound != 0) {
			step = &sTrail[(sStep - cat->isFound * CAT_STEP) & (TRAIL_COUNT - 1)];
			cat->x = step->x;
			cat->y = step->y;
			continue;
		}
		dx = cat->x - (sX >> 8);
		dy = cat->y - (sY >> 8);
		if ((sPower > 0) && (dx * dx + dy * dy < CAT_TOUCH * CAT_TOUCH)) {
			sFound++;
			cat->isFound = sFound;			// 何番目に付いてくるか
		}
	}
}
//--------------------------------------------------------------------------------------------------
// Light
// Desc		: 灯の場所と大きさを決める。炎なので、揺れる。猫が全部見つかったら、広がって、影がなくなる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Light(void)
{
	if (((padTrigger() & KPORT_PAD_4) != 0) && (sDawn == 0)) {
		sIsLit = !sIsLit;
	}
	if ((padTrigger() & KPORT_PAD_3) != 0) {
		sShape = (sShape + 1) % SHAPE_COUNT;
	}
	sPower += sIsLit ? POWER_STEP : -POWER_STEP;
	sPower = (sPower < 0) ? 0 : ((sPower > POWER_MAX) ? POWER_MAX : sPower);

	sLightX = (sX >> 8) - sCameraX + (sIsLeft ? -TORCH_X : TORCH_X);
	sLightY = (sY >> 8) - sCameraY + TORCH_Y;
	sRadius = LIGHT_RADIUS + ((sineGet(sFrame * 23) + sineGet(sFrame * 57)) * 2 / SINE_ONE) + Random(3) - 1;

	if (sFound == CAT_COUNT) {
		sDawn++;
		sRadius += sDawn * DAWN_STEP;
		if (sDawn == DAWN_RADIUS / DAWN_STEP) {
			screenSetPlanes(NT_SHOW_SPRITE);
		}
		if (sDawn == DAWN_TIME) {			// もう一度、暗くする
			HideCats();
			sPower = 0;
			screenSetPlanes(PLANES);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// MakeCircle
// Desc		: 線ごとの、円の半分の幅。隣の線からはほとんど変わらないので、平方根は使わず、1ずつ直していく
// Param	: 受け取る場所
//			: 半径
//			: 中心の線
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeCircle(unsigned char *holes, int radius, int centerY)
{
	int line;
	int end;
	int dy;
	int width;

	line = (centerY - radius < 0) ? 0 : (centerY - radius);
	end = (centerY + radius >= LINE_COUNT) ? (LINE_COUNT - 1) : (centerY + radius);
	width = 0;
	for (; line <= end; line++) {
		dy = line - centerY;
		while ((width + 1) * (width + 1) + dy * dy <= radius * radius) {
			width++;
		}
		while (width * width + dy * dy > radius * radius) {
			width--;
		}
		holes[line] = (width > HOLE_MAX) ? HOLE_MAX : width;
	}
}
//--------------------------------------------------------------------------------------------------
// MakeHoles
// Desc		: 線ごとの、穴の半分の幅を決める。ここを変えれば、どんな形にもなる（左右が同じなら）
// Param	: 受け取る場所
//			: 大きさ
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeHoles(unsigned char *holes, int radius)
{
	int line;
	int dy;
	int width;

	for (line = 0; line < LINE_COUNT; line++) {
		holes[line] = 0;
	}
	if (radius <= 0) {
		return;
	}
	if (sShape == SHAPE_CIRCLE) {
		MakeCircle(holes, radius, sLightY);
		return;
	}
	if (sShape == SHAPE_KEYHOLE) {
		MakeCircle(holes, radius * 5 / 8, sLightY - radius / 4);
	}
	for (line = 0; line < LINE_COUNT; line++) {
		dy = line - sLightY;
		if (sShape == SHAPE_DIAMOND) {
			width = radius * 5 / 4 - ((dy < 0) ? -dy : dy);
		}
		else {
			width = ((dy < 0) || (dy > radius * 9 / 8)) ? 0 : (radius / 5 + dy * 3 / 8);
		}
		width = (width > HOLE_MAX) ? HOLE_MAX : width;
		if (width > holes[line]) {
			holes[line] = width;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// MakeShade
// Desc		: 影の表を作る。線ごとに、3面それぞれで、穴の幅と同じ番号の行を出す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeShade(void)
{
	static const short scrolls[SHADE_COUNT] = { KING_BG_SCROLL_Y0, KING_BG_SCROLL_Y1, KING_BG_SCROLL_Y2 };
	int isText;
	int isDark;
	int width;
	int line;
	int i;

	for (i = 0; i < SHADE_COUNT; i++) {
		MakeHoles(sHoles[i], (sRadius + sRings[i]) * sPower / POWER_MAX);
	}

	isText = screenIsText();
	isDark = 0;
	rasterBegin();
	for (line = 0; line < LINE_COUNT; line++) {
		// 一番外の影に穴がなければ、その線は全部影。次に穴が空くまで、書き換えなくてよい
		if ((sHoles[SHADE_COUNT - 1][line] == 0) && isDark && !(isText && ((line == TEXT_TOP) || (line == TEXT_TOP_END) || (line == TEXT_BOTTOM)))) {
			continue;
		}
		rasterLine(line);
		if (line == 0) {
			rasterSet(KING_BG_SCROLL_X0, SHADE_CENTER - sLightX);
			rasterSet(KING_BG_SCROLL_X1, SHADE_CENTER - sLightX);
			rasterSet(KING_BG_SCROLL_X2, SHADE_CENTER - sLightX);
			rasterSetNt(NT_PRIORITY0, PRIORITY_DARK);
		}
		if (isText && ((line == TEXT_TOP) || (line == TEXT_BOTTOM))) {
			rasterSetNt(NT_PRIORITY0, SCREEN_PRIORITY);
		}
		if (isText && (line == TEXT_TOP_END)) {
			rasterSetNt(NT_PRIORITY0, PRIORITY_DARK);
		}
		isDark = (sHoles[SHADE_COUNT - 1][line] == 0);
		for (i = 0; i < SHADE_COUNT; i++) {
			width = sHoles[i][line];
			if (!isDark && (width != 0)) {
				width += sineGet(line * 90 + sFrame * 70) * 3 / (SINE_ONE * 2);		// 縁のゆらぎ
				width = (width < 0) ? 0 : ((width > HOLE_MAX) ? HOLE_MAX : width);
			}
			rasterSet(scrolls[i], isDark ? SHADE_DARK : (width - line));
		}
	}
	rasterEnd();
}
//--------------------------------------------------------------------------------------------------
// AddSprite
// Desc		: スプライトを1枚足す。先に足したものが手前。画面の外のものは、足さない
// Param	: 画面の X（左の端）
//			: 画面の Y（上の端）
//			: 絵の番号
//			: 属性
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddSprite(int x, int y, int picture, int attribute)
{
	unsigned short *sprite;

	if ((sSpriteCount >= SPRITE_MAX) || (x <= -CELL_SIZE) || (x >= SCREEN_WIDTH) || (y <= -CELL_SIZE * 2) || (y >= LINE_COUNT)) {
		return;
	}
	sprite = sSprites[sSpriteCount++];
	sprite[0] = y + SPRITE_TOP;
	sprite[1] = x + SPRITE_LEFT;
	sprite[2] = (SCREEN_VRAM_SPRITE >> 5) + picture * 2;
	sprite[3] = attribute;
}
//--------------------------------------------------------------------------------------------------
// AddCat
// Desc		: 猫を足す。体は SPBG を立てないので、影の奥。目は立てるので、影より手前で光る
// Param	: 猫の番号
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddCat(int no)
{
	const CAT *cat;
	int isBlink;
	int isLeft;
	int walk;
	int dx;
	int dy;
	int x;
	int y;

	cat = &sCats[no];
	x = cat->x - sCameraX - CELL_SIZE / 2;
	y = cat->y - sCameraY - CELL_SIZE + 2;
	isBlink = ((sFrame + no * 53) % 170) < 8;
	if (cat->isFound && sIsWalking) {
		isLeft = sTrail[(sStep - cat->isFound * CAT_STEP) & (TRAIL_COUNT - 1)].isLeft;
		walk = ((sFrame + no * 5) >> 3) & 1;
		AddSprite(x, y, PICTURE_CAT + 2 + walk, PALETTE_CAT | (isLeft ? SPRITE_FLIP_X : 0));
		return;
	}
	// 灯が届いていなければ、目だけが見える
	dx = x + CELL_SIZE / 2 - sLightX;
	dy = y + CELL_SIZE / 2 - sLightY;
	walk = (sRadius + sRings[1]) * sPower / POWER_MAX;
	if (dx * dx + dy * dy > walk * walk) {
		AddSprite(x, y, PICTURE_EYES + isBlink, PALETTE_CAT | SPRITE_FRONT);
	}
	AddSprite(x, y, PICTURE_CAT + isBlink, PALETTE_CAT);
}
//--------------------------------------------------------------------------------------------------
// MakeSprites
// Desc		: 人、松明、猫のスプライトの表を作る。画面の下にいるものほど手前
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeSprites(void)
{
	int flip;
	int picture;
	int x;
	int y;
	int i;

	sSpriteCount = 0;
	flip = sIsLeft ? SPRITE_FLIP_X : 0;
	x = (sX >> 8) - sCameraX - CELL_SIZE / 2;
	y = (sY >> 8) - sCameraY - CELL_SIZE * 2 + 2;

	for (i = 0; i < CAT_COUNT; i++) {
		if (sCats[i].y > (sY >> 8)) {
			AddCat(i);
		}
	}
	if (sPower > POWER_MAX / 4) {
		AddSprite(x + (sIsLeft ? -TORCH_X : TORCH_X), y + 6, sFirePictures[(sFrame >> 2) & 3], PALETTE_FIRE);
	}
	picture = sIsWalking ? sKidPictures[(sFrame >> 3) & 3] : 0;
	AddSprite(x, y, picture, PALETTE_KID | SIZE_16X32 | flip);
	for (i = 0; i < CAT_COUNT; i++) {
		if (sCats[i].y <= (sY >> 8)) {
			AddCat(i);
		}
	}
	sup_write_vram(0, SCREEN_VRAM_SAT, sSprites[0], sSpriteCount * 4);
	sup_fill_vram(0, SCREEN_VRAM_SAT + sSpriteCount * 4, 0, (SPRITE_MAX - sSpriteCount) * 4);
}
//--------------------------------------------------------------------------------------------------
// torchInit
// Desc		: ダンジョンを2個目の HuC6270 に、影を KING に送る
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void torchInit(void)
{
	// 4色なので、1面につき、BAT と CG を1回ずつ。3面でも、バンク0 に収まる
	static const unsigned short program[PLANE_PROGRAM] = {
		KING_BG_READ_BAT(0), KING_BG_READ_BAT(1), KING_BG_READ_BLOCK(0, 0), KING_BG_READ_BLOCK(1, 0),
		KING_BG_READ_BAT(2), KING_BG_READ_NONE, KING_BG_READ_BLOCK(2, 0), KING_BG_READ_NONE,
		KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
		KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	};
	int i;

	sup_write_reg(DUNGEON_CHIP, SUP_MEMORY_WIDTH, SUP_BG_64X64);
	fileMapToSup(gDungeonMap, DUNGEON_CHIP, VRAM_BAT, VRAM_CG / TILE_WORDS);
	filePictureToSup(gDungeonScg, DUNGEON_CHIP, VRAM_CG);
	filePictureToSup(gHeroSsg, 0, SCREEN_VRAM_SPRITE);
	fileMapToKing(gShadeMap, KRAM_BAT, 0);
	filePictureToKing(gShadeKcg, KRAM_CG);
	for (i = 0; i < 3; i++) {
		fileClut(gTorchClut, i);
	}

	planeProgram(program);
	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_BLOCK_4COLOR) | KING_BG_PLANE(1, KING_BG_BLOCK_4COLOR) | KING_BG_PLANE(2, KING_BG_BLOCK_4COLOR));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ORDER(0, 1) | KING_BG_ORDER(1, 2) | KING_BG_ORDER(2, 3));
	king_write_reg(KING_BG_WRAP, 7);
	king_write_reg(KING_BG_BAT0, PLANE_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_CG0, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_SUB_BAT0, PLANE_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_SUB_CG0, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_BAT1, PLANE_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_CG1, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_BAT2, PLANE_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_CG2, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(9, 9) | KING_BG_SUB_SIZE(9, 9));
	king_write_reg(KING_BG_SIZE1, KING_BG_SIZE(9, 9));
	king_write_reg(KING_BG_SIZE2, KING_BG_SIZE(9, 9));

	// セロファン。KING の3面は、中で1枚に決まってから出てくるので、影どうしは重ならない
	// その代わり、どの面が出たかで、濃さを変えられる。A が影、B が奥のダンジョン
	nt_write_reg(NT_PALETTE_BASE1, NT_PALETTE_BASE(PALETTE_SHADE(0), PALETTE_SHADE(1)));
	nt_write_reg(NT_PALETTE_BASE2, NT_PALETTE_BASE(PALETTE_SHADE(2), PALETTE_SHADE(2)));
	nt_write_reg(NT_PRIORITY0, PRIORITY_DARK);
	nt_write_reg(NT_BLEND1_A, NT_BLEND_RATE(3, 3, 3));
	nt_write_reg(NT_BLEND1_B, NT_BLEND_RATE(5, 5, 5));
	nt_write_reg(NT_BLEND2_A, NT_BLEND_RATE(5, 5, 5));
	nt_write_reg(NT_BLEND2_B, NT_BLEND_RATE(3, 3, 3));
	nt_write_reg(NT_BLEND3_A, NT_BLEND_RATE(7, 7, 7));
	nt_write_reg(NT_BLEND3_B, NT_BLEND_RATE(1, 1, 1));
	nt_write_reg(NT_BLEND, NT_BLEND_KING0(1) | NT_BLEND_KING1(2) | NT_BLEND_KING2(3));

	sRandom = 20270102;
	sFrame = 0;
	sShape = SHAPE_CIRCLE;
	sIsLit = 1;
	sPower = 0;
	sStep = 0;
	sIsLeft = 0;
	sX = (START_X * CELL_SIZE + CELL_SIZE / 2) * ONE;
	sY = (START_Y * CELL_SIZE + CELL_SIZE - 2) * ONE;
	for (i = 0; i < TRAIL_COUNT; i++) {
		sTrail[i].x = sX >> 8;
		sTrail[i].y = sY >> 8;
		sTrail[i].isLeft = 0;
	}
	HideCats();
	sCameraX = 0;
	sCameraY = 0;
	Walk();
	sup_write_reg(DUNGEON_CHIP, SUP_CONTROL, SUP_STEP_1 | SUP_SHOW_BG);
	screenSetPlanes(PLANES);
}
//--------------------------------------------------------------------------------------------------
// torchUpdate
// Desc		: 歩いて、猫を探す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void torchUpdate(void)
{
	// 影の表もスプライトの表も、次の画面から効く。スクロールはすぐに効くので、1画面前の場所を書いて、そろえる
	sup_write_reg(DUNGEON_CHIP, SUP_SCROLL_X, sCameraX);
	sup_write_reg(DUNGEON_CHIP, SUP_SCROLL_Y, sCameraY);

	sFrame++;
	Walk();
	FindCats();
	Light();
	MakeShade();
	MakeSprites();
}
