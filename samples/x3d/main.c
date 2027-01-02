//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: 拡張ライブラリ huzx3d の見本。モアになって、草原を歩く
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huzx/huzx3d.h>
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "bird.h"
#include "pad.h"
#include "tick.h"

#define	HEAP_WORDS			(8192)
#define	BIRD_COUNT			(3)
#define	TICKS_MAX			(8)			// 1枚に時間がかかりすぎたときも、一度に進めるのはここまで

// 色の番号（C）。art/moa.ame の材質と同じ
#define	COLOR_BODY			(1)
#define	COLOR_LEAF			(5)
#define	COLOR_GRASS			(6)
#define	COLOR_COUNT			(7)

#define	CAMERA_DISTANCE		(HUZX3D_CM(300))
#define	CAMERA_HEIGHT		(HUZX3D_CM(75))
#define	CAMERA_PITCH		(10)

// build.sh が、ファイルから作る（data.c）
extern const unsigned short gGroundAmdl[];
extern const unsigned short gLeafAmdl[];
extern const unsigned short gMoaClpk[];

static int sHeap[HEAP_WORDS];
static HUZX3DMATERIAL *sMaterials[COLOR_COUNT + 1];
static HUZX3DMODEL *sGround;
static HUZX3DMODEL *sLeaf;
static BIRD sBirds[BIRD_COUNT];
static int sCameraAngle;				// 1周が 256 << 8

static void InitScreen(void);
static int CreateScene(void);
static int ReadWant(void);
static void SetLeaf(void);
static void SetCamera(int ticks);

//--------------------------------------------------------------------------------------------------
// InitScreen
// Desc		: HuC6261 を決める。HuC6273 だけを出す。画面の重なりは、ライブラリは決めない
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitScreen(void)
{
	static const unsigned short sSky = NT_COLOR(150, 10, 6);		// 何も描いていない所に出る

	nt_write_palette(0, &sSky, 1);
	nt_write_reg(NT_PALETTE_BASE0, NT_PALETTE_BASE(0, 256));		// HuC6273 のときは、いつもこの値
	nt_write_reg(NT_PRIORITY0, NT_PRIORITY_SUP(6, 7, 0));			// HuC6273 の重なり。2つを続いた数にする
	nt_write_reg(NT_PRIORITY1, 0);
	nt_write_reg(NT_BLEND, 0);
	// HuC6273 を出すときも、HuC6270 の BG とスプライトの、両方を表示にする
	nt_write_reg(NT_CONTROL, NT_LINE_263 | NT_DOT_5MHZ | NT_SHOW_BG | NT_SHOW_SPRITE);
}
//--------------------------------------------------------------------------------------------------
// CreateScene
// Desc		: 材質とモデルを作る
// Param	: なし
// Return	: 0=成功
//			: 負の数=メモリが足りない
//--------------------------------------------------------------------------------------------------
static int CreateScene(void)
{
	static const HUZX3DLIGHT sSun = { { -1700, 3000, 2200 }, HUZX3D_ONE / 2, HUZX3D_ONE / 3, 0 };
	int i;

	huzx3dSetLens(HUZX3D_ONE / 2, HUZX3D_CM(50), HUZX3D_CM(2000));
	huzx3dSetAmbient(HUZX3D_ONE / 4);
	huzx3dSetLight(0, &sSun);

	// 色は、1つのファイルに全部入っている。1回送ればよい
	for (i = 1; i <= COLOR_COUNT; i++) {
		sMaterials[i] = huzx3dCreateColorMaterial(i, (i == 1) ? gMoaClpk : 0);
	}
	sGround = huzx3dCreateModel(gGroundAmdl);
	sLeaf = huzx3dCreateModel(gLeafAmdl);
	if ((sGround == 0) || (sLeaf == 0)) {
		return (-1);
	}
	huzx3dSetMaterial(sGround, 0, sMaterials[COLOR_GRASS]);
	huzx3dSetMaterial(sGround, 1, sMaterials[COLOR_GRASS + 1]);
	huzx3dSetMaterial(sLeaf, 0, sMaterials[COLOR_LEAF]);

	// 同じファイルから作るので、形は、テクスチャのメモリに1つしか置かれない
	for (i = 0; i < BIRD_COUNT; i++) {
		if (birdCreate(&sBirds[i], &sMaterials[COLOR_BODY], HUZX3D_CM(130) * ((i + 1) / 2) * ((i & 1) ? -1 : 1), HUZX3D_CM(-60) * i, i * 30) < 0) {
			return (-1);
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// ReadWant
// Desc		: パッドから、したいことを決める
// Param	: なし
// Return	: BIRD_*
//--------------------------------------------------------------------------------------------------
static int ReadWant(void)
{
	int pad;
	int want;

	pad = padNow();
	want = 0;
	if ((pad & KPORT_PAD_LEFT) != 0) {
		want |= BIRD_LEFT;
	}
	if ((pad & KPORT_PAD_RIGHT) != 0) {
		want |= BIRD_RIGHT;
	}
	if ((pad & KPORT_PAD_UP) != 0) {
		want |= BIRD_GO;
	}
	if ((pad & KPORT_PAD_1) != 0) {
		want |= BIRD_RUN;
	}
	if ((padTrigger() & KPORT_PAD_2) != 0) {
		want |= BIRD_PECK;
	}
	return (want);
}
//--------------------------------------------------------------------------------------------------
// SetLeaf
// Desc		: 葉を、くちばしの先に付ける。頭のボーンに付いて動く
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SetLeaf(void)
{
	HUZX3DMATRIX head;
	HUZX3DMATRIX offset;
	HUZX3DMATRIX world;

	huzx3dGetBoneMatrix(sBirds[0].model, sBirds[0].head, &head);
	huzx3dMatrixIdentity(&offset);
	offset.t[1] = -HUZX3D_CM(1);
	offset.t[2] = HUZX3D_CM(14);
	huzx3dMatrixMultiply(&world, &head, &offset);
	huzx3dSetWorld(sLeaf, &world);
}
//--------------------------------------------------------------------------------------------------
// SetCamera
// Desc		: 自分の後ろから、少し遅れてついていく
// Param	: 進んだ時間
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SetCamera(int ticks)
{
	HUZX3DMATRIX move;
	HUZX3DMATRIX turn;
	HUZX3DMATRIX view;
	HUZX3DMATRIX out;
	int i;

	for (i = 0; i < ticks; i++) {
		sCameraAngle += (sBirds[0].angle + (150 << 8) - sCameraAngle) >> 5;
	}
	huzx3dMatrixIdentity(&move);
	move.t[0] = -(sBirds[0].x >> 8);
	move.t[1] = -CAMERA_HEIGHT;
	move.t[2] = -(sBirds[0].z >> 8);
	huzx3dMatrixRotateY(&turn, -(sCameraAngle >> 8));
	huzx3dMatrixMultiply(&view, &turn, &move);
	huzx3dMatrixRotateX(&turn, CAMERA_PITCH);
	turn.t[2] = -CAMERA_DISTANCE;
	huzx3dMatrixMultiply(&out, &turn, &view);
	huzx3dSetCamera(&out);
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: 草原を歩く。RUN で終わる
// Param	: なし
// Return	: 0=ふつうに終わった
//			: 負の数=始められなかった
//--------------------------------------------------------------------------------------------------
int main(void)
{
	int isLeaf;
	int ticks;
	int last;
	int now;
	int i;

	nt_write_reg(NT_CONTROL, 0);			// 準備ができるまで、何も出さない
	sup_write_reg(0, SUP_CONTROL, 0);		// HuC6270 と KING は使わない
	sup_write_reg(1, SUP_CONTROL, 0);
	king_write_reg(KING_BG_MODE, 0);
	king_write_reg(KING_BG_PRIORITY, 0);
	if ((huzx3dInit(sHeap, sizeof(sHeap)) < 0) || (CreateScene() < 0)) {
		return (-1);
	}
	InitScreen();
	padInit();
	tickInit();

	isLeaf = 1;
	last = 0;
	sCameraAngle = 150 << 8;
	for (;;) {
		padUpdate();
		if ((padTrigger() & KPORT_PAD_RUN) != 0) {
			break;
		}
		if ((padTrigger() & KPORT_PAD_3) != 0) {		// 葉をくわえる、放す
			isLeaf = !isLeaf;
		}
		now = tickGet();
		ticks = now - last;
		last = now;
		if (ticks > TICKS_MAX) {
			ticks = TICKS_MAX;
		}

		// 前の1枚を HuC6273 が描いている間に、次の計算をする。描き終わるのは、huzx3dRender が待つ
		for (i = 0; i < BIRD_COUNT; i++) {
			birdUpdate(&sBirds[i], (i == 0) ? ReadWant() : birdThink(&sBirds[i], ticks), ticks);
			huzx3dAddRenderOrder(sBirds[i].model);
		}
		if (isLeaf) {
			SetLeaf();
			huzx3dAddRenderOrder(sLeaf);
		}
		huzx3dAddRenderOrder(sGround);
		SetCamera(ticks);
		huzx3dRender();
		huzx3dPresent();
	}
	tickExit();
	nt_write_reg(NT_CONTROL, 0);
	huzx3dExit();
	return (0);
}
