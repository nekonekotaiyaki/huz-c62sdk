//--------------------------------------------------------------------------------------------------
// File		: model.c
// Desc		: 形を組み立てる。円柱や箱を並べて、HuC6273 のコマンドの列（マクロ）にして、テクスチャのメモリに置く
//			: 面は、どれも三角形の帯（ストリップ）で作る。1頂点で三角形が1つ増えるので、速い
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/aurora.h>
#include "math3d.h"
#include "model.h"

#define	BUFFER_WORDS		(16384)		// 1つの形の最大
#define	BANK_FIRST			(1)			// 形を置く、最初のバンク
#define	BANK_BYTES			(0x10000L)
#define	VERTEX_BITS			(3)			// 1m を 256 から 2048（頂点の座標。16m で 1.0）にする
#define	NORMAL_MAX			(0x7FFF)

static unsigned short sBuffer[BUFFER_WORDS];
static unsigned short *sPointer;		// 次に書くところ
static unsigned short *sHead;			// 作りかけのコマンドの、先頭の語
static int sBank;
static int sAddress;

static void BeginStrip(void);
static void EndStrip(void);
static void Vertex(int axis, int a, int u, int v, int na, int nu, int nv);
static void Face(int axis, int a, int u0, int u1, int v0, int v1, int isBack);

//--------------------------------------------------------------------------------------------------
// BeginStrip
// Desc		: 三角形の帯を始める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void BeginStrip(void)
{
	sHead = sPointer;
	*sPointer++ = AURORA_CMD_TRIANGLE_STRIP | AURORA_VERTEX_D_N;
}
//--------------------------------------------------------------------------------------------------
// EndStrip
// Desc		: 三角形の帯を終わる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void EndStrip(void)
{
	aurora_end_command(sHead, sPointer);
}
//--------------------------------------------------------------------------------------------------
// Vertex
// Desc		: 頂点を1つ足す
// Param	: AXIS_*
//			: 軸の方向の位置
//			: u
//			: v
//			: 法線（ROT_ONE が 1.0）。軸の方向
//			: u
//			: v
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Vertex(int axis, int a, int u, int v, int na, int nu, int nv)
{
	int position[3];
	int normal[3];
	int i;

	position[axis] = a;
	position[(axis + 1) % 3] = u;
	position[(axis + 2) % 3] = v;
	normal[axis] = na;
	normal[(axis + 1) % 3] = nu;
	normal[(axis + 2) % 3] = nv;

	for (i = 0; i < 3; i++) {
		*sPointer++ = position[i] << VERTEX_BITS;
	}
	for (i = 0; i < 3; i++) {
		*sPointer++ = (normal[i] * NORMAL_MAX) >> ROT_BITS;
	}
}
//--------------------------------------------------------------------------------------------------
// Face
// Desc		: 軸に垂直な、四角い面を1枚作る
// Param	: AXIS_*
//			: 軸の方向の位置
//			: u の範囲
//			: v の範囲
//			: 軸の負のほうを向く
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Face(int axis, int a, int u0, int u1, int v0, int v1, int isBack)
{
	int n;

	n = isBack ? -ROT_ONE : ROT_ONE;
	BeginStrip();
	Vertex(axis, a, u0, v0, n, 0, 0);
	if (isBack) {
		Vertex(axis, a, u0, v1, n, 0, 0);
		Vertex(axis, a, u1, v0, n, 0, 0);
	}
	else {
		Vertex(axis, a, u1, v0, n, 0, 0);
		Vertex(axis, a, u0, v1, n, 0, 0);
	}
	Vertex(axis, a, u1, v1, n, 0, 0);
	EndStrip();
}
//--------------------------------------------------------------------------------------------------
// modelInit
// Desc		: 使えるようにする。置いた形は、全部なくなる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void modelInit(void)
{
	sBank = BANK_FIRST;
	sAddress = 0;
}
//--------------------------------------------------------------------------------------------------
// modelBegin
// Desc		: 形を作り始める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void modelBegin(void)
{
	sPointer = sBuffer;
}
//--------------------------------------------------------------------------------------------------
// modelEnd
// Desc		: 形を作り終わる。テクスチャのメモリに置く
// Param	: 置いた場所の出力先
// Return	: なし
//--------------------------------------------------------------------------------------------------
void modelEnd(MODEL *model)
{
	int words;

	words = sPointer - sBuffer;
	if (sAddress + words * 2 > BANK_BYTES) {
		sBank++;
		sAddress = 0;
	}
	model->bank = sBank;
	model->address = (int)sAddress;
	model->words = words;
	aurora_write_texture_packed(sBank, (int)sAddress, sBuffer, words);
	sAddress += words * 2;
}
//--------------------------------------------------------------------------------------------------
// modelColor
// Desc		: このあとの面の色を決める
// Param	: 色の番号（view.h の COLOR_*）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void modelColor(int color)
{
	*sPointer++ = AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_DEFAULT_COLOR, 1);
	*sPointer++ = 0x0F00 | color;		// 明るさは最大にしておいて、光の計算で暗くする
}
//--------------------------------------------------------------------------------------------------
// modelBox
// Desc		: 箱を作る
// Param	: X の範囲（小さいほう）
//			: （大きいほう）
//			: Y の範囲
//			: （大きいほう）
//			: Z の範囲
//			: （大きいほう）
//			: 作る面（FACE_*）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void modelBox(int x0, int x1, int y0, int y1, int z0, int z1, int faces)
{
	if ((faces & FACE_X0) != 0) {
		Face(AXIS_X, x0, y0, y1, z0, z1, 1);
	}
	if ((faces & FACE_X1) != 0) {
		Face(AXIS_X, x1, y0, y1, z0, z1, 0);
	}
	if ((faces & FACE_Y0) != 0) {
		Face(AXIS_Y, y0, z0, z1, x0, x1, 1);
	}
	if ((faces & FACE_Y1) != 0) {
		Face(AXIS_Y, y1, z0, z1, x0, x1, 0);
	}
	if ((faces & FACE_Z0) != 0) {
		Face(AXIS_Z, z0, x0, x1, y0, y1, 1);
	}
	if ((faces & FACE_Z1) != 0) {
		Face(AXIS_Z, z1, x0, x1, y0, y1, 0);
	}
}
//--------------------------------------------------------------------------------------------------
// modelTube
// Desc		: 円柱の側面を作る。両端の半径を変えると、円すいになる。角度を区切ると、かまぼこ形になる
// Param	: 軸（AXIS_*）
//			: 軸の方向の範囲（小さいほう）
//			: （大きいほう）
//			: 中心の u
//			: v
//			: 小さいほうの半径
//			: 大きいほうの半径
//			: 角度の始め。0 が u の方向で、v の方向へ回る
//			: 角度の終わり
//			: 分ける数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void modelTube(int axis, int a0, int a1, int u, int v, int r0, int r1, int start, int end, int sides)
{
	int cos;
	int sin;
	int angle;
	int i;

	BeginStrip();
	for (i = 0; i <= sides; i++) {
		angle = start + (end - start) * i / sides;
		cos = mathCos(angle);
		sin = mathSin(angle);
		Vertex(axis, a1, u + ((r1 * cos) >> ROT_BITS), v + ((r1 * sin) >> ROT_BITS), 0, cos, sin);
		Vertex(axis, a0, u + ((r0 * cos) >> ROT_BITS), v + ((r0 * sin) >> ROT_BITS), 0, cos, sin);
	}
	EndStrip();
}
//--------------------------------------------------------------------------------------------------
// modelDisc
// Desc		: 円の面を作る。角度を区切ると、弓形になる
// Param	: 向き（AXIS_*）
//			: 軸の方向の位置
//			: 中心の u
//			: v
//			: 半径
//			: 角度の始め
//			: 角度の終わり
//			: 分ける数
//			: 軸の負のほうを向く
// Return	: なし
//--------------------------------------------------------------------------------------------------
void modelDisc(int axis, int a, int u, int v, int r, int start, int end, int sides, int isBack)
{
	int n;
	int count;
	int no;
	int angle;
	int i;

	// ふちの点を、0、1、最後、2、最後の1つ前…… と、両側から交互に取る
	n = isBack ? -ROT_ONE : ROT_ONE;
	count = (end - start == ANGLE_ONE) ? sides : (sides + 1);
	BeginStrip();
	for (i = 0; i < count; i++) {
		no = ((i & 1) != 0) ? (i / 2 + 1) : ((count - i / 2) % count);
		if (isBack) {
			no = (count - no) % count;
		}
		angle = start + (end - start) * no / sides;
		Vertex(axis, a, u + ((r * mathCos(angle)) >> ROT_BITS), v + ((r * mathSin(angle)) >> ROT_BITS), n, 0, 0);
	}
	EndStrip();
}
//--------------------------------------------------------------------------------------------------
// modelRing
// Desc		: 輪の面を作る
// Param	: 向き（AXIS_*）
//			: 軸の方向の位置
//			: 中心の u
//			: v
//			: 内側の半径
//			: 外側の半径
//			: 分ける数
//			: 軸の負のほうを向く
// Return	: なし
//--------------------------------------------------------------------------------------------------
void modelRing(int axis, int a, int u, int v, int rIn, int rOut, int sides, int isBack)
{
	int n;
	int cos;
	int sin;
	int angle;
	int i;

	n = isBack ? -ROT_ONE : ROT_ONE;
	BeginStrip();
	for (i = 0; i <= sides; i++) {
		angle = ANGLE_ONE * i / sides;
		cos = mathCos(isBack ? -angle : angle);
		sin = mathSin(isBack ? -angle : angle);
		Vertex(axis, a, u + ((rIn * cos) >> ROT_BITS), v + ((rIn * sin) >> ROT_BITS), n, 0, 0);
		Vertex(axis, a, u + ((rOut * cos) >> ROT_BITS), v + ((rOut * sin) >> ROT_BITS), n, 0, 0);
	}
	EndStrip();
}
