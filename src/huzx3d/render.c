//--------------------------------------------------------------------------------------------------
// File		: render.c
// Desc		: カメラ、光、描画
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "x3d.h"

#define	FINE_BITS			(6)				// 小さなモデルの行列が粗くならないように、計算の途中で持つ細かさ
#define	LENS_X_BITS			(7)
#define	LENS_Z_BITS			(8)			// これより細かくすると、大きなモデルであふれる
#define	REGISTER_MAX		(0x7FFF)
#define	RADIUS(unit)		((unit) + ((unit) >> 1) + ((unit) >> 2))	// 頂点は、縦横高さが unit の箱の中。その角までの長さ

#define	LIGHT_WORDS			(4 + 4 + 6)
#define	MATERIAL_WORDS		(2 + 3 + 2)
#define	MODE_WORDS			(2 + 2)

// 描いているモデルと、最後に送ったもの
typedef struct _DRAW {
	HUZX3DMODEL				*model;
	int						bone;
	const unsigned short	*matrix;		// 0 なら、画面の外
	const HUZX3DMATERIAL	*material;
} DRAW;

// 始めの光。huz-AME と同じ、左上の手前から1つ
static const HUZX3DLIGHT sLight = { { -1884, 2458, 2683 }, 2048, 1024, 1 };

static int Abs(int value);
static int ToFixed(int value);
static int PutMatrix(unsigned short *p, const HUZX3DMATRIX *m, int unit);
static void PutNormal(unsigned short *p, const HUZX3DMATRIX *m);
static void SendLights(void);
static void SendMode(int holes, int isTwoSided);
static void SendMaterial(const HUZX3DMATERIAL *material);
static void PrepareModel(HUZX3DMODEL *model);
static void StartDraw(DRAW *draw, HUZX3DMODEL *model);
static void DrawPart(DRAW *draw, const PART *part, int bank, int address);
static void DrawParts(HUZX3DMODEL *model, int from, int to);
static void DrawJoint(HUZX3DMODEL *model);
static void DrawMasks(void);

//--------------------------------------------------------------------------------------------------
// Abs
// Desc		: 絶対値
// Param	: 数
// Return	: 絶対値
//--------------------------------------------------------------------------------------------------
static int Abs(int value)
{
	return ((value < 0) ? -value : value);
}
//--------------------------------------------------------------------------------------------------
// ToFixed
// Desc		: 1.0 が 4096 の数を、1.0 が 32768 の数にする。1.0 は入らないので、一番近い数にする
// Param	: 数
// Return	: 数
//--------------------------------------------------------------------------------------------------
static int ToFixed(int value)
{
	value <<= 3;
	return ((value > REGISTER_MAX) ? REGISTER_MAX : ((value < -REGISTER_MAX) ? -REGISTER_MAX : value));
}
//--------------------------------------------------------------------------------------------------
// huzx3dDefaults
// Desc		: カメラ、光、明るさと色の分け方を、始めの値にする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dDefaults(void)
{
	huzx3dMatrixIdentity(&gHuzx3d.view);
	huzx3dSetLens(HUZX3D_ONE / 2, HUZX3D_ONE / 2, HUZX3D_ONE * 50);
	huzx3dSetAmbient(HUZX3D_ONE / 3);
	huzx3dSetLight(0, &sLight);
	huzx3dSetLight(1, 0);
	huzx3dSetColorMode(AURORA_PE_I4C5);
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetCamera
// Desc		: カメラを決める
// Param	: 世界から、カメラへ動かす行列
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetCamera(const HUZX3DMATRIX *view)
{
	gHuzx3d.view = *view;
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetLens
// Desc		: 見える広さと、描く範囲を決める。割り算をするので、毎フレームは呼ばないほうがよい
// Param	: 距離 1.0 のところで見える、横幅の半分。小さいほど望遠になる
//			: これより近いものは描かない
//			: これより遠いものは描かない
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetLens(int wide, int near_z, int far_z)
{
	gHuzx3d.lensX = (HUZX3D_ONE << LENS_X_BITS) / wide;
	// 奥行きは、near で 0、far で -1 になる。(Z + near) × far ÷ (far - near)
	gHuzx3d.lensZ = ((far_z >> 4) << LENS_Z_BITS) / ((far_z - near_z) >> 4);
	gHuzx3d.nearZ = near_z;
	gHuzx3d.farZ = far_z;
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetAmbient
// Desc		: 環境光を決める。光の当たらない所の明るさになる
// Param	: 強さ（0〜HUZX3D_ONE）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetAmbient(int rate)
{
	gHuzx3d.ambient = rate;
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetLight
// Desc		: 光を決める
// Param	: 0 か 1
//			: 光（写すので、あとで変えてもよい）。0 なら消す
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetLight(int no, const HUZX3DLIGHT *light)
{
	if (light != 0) {
		gHuzx3d.lights[no] = *light;
	}
	else {
		gHuzx3d.lights[no].diffuse = 0;
		gHuzx3d.lights[no].specular = 0;
	}
}
//--------------------------------------------------------------------------------------------------
// huzx3dAddRenderOrder
// Desc		: 描くモデルを、並びに足す。奥行きを比べるので、順番は絵には関わらない。手前のものから並べると、隠れる所を描かずに済む
// Param	: モデル
// Return	: 0。いっぱいなら -1
//--------------------------------------------------------------------------------------------------
int huzx3dAddRenderOrder(HUZX3DMODEL *model)
{
	if (gHuzx3d.orderCount >= HUZX3D_ORDER_MAX) {
		return (-1);
	}
	gHuzx3d.orders[gHuzx3d.orderCount++] = model;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// PutMatrix
// Desc		: 座標の行列のコマンドを作る
//			: 4行目で距離を求めて、HuC6273 が割る。全体を何倍にしても、割ると元に戻るので、入る中で一番大きい数にして、細かく計算させる
// Param	: 書くところ
//			: カメラから見た、ボーンの向きと位置
//			: 頂点の座標の 1.0 の長さ
// Return	: 1 なら描ける。0 は、画面の外
//--------------------------------------------------------------------------------------------------
static int PutMatrix(unsigned short *p, const HUZX3DMATRIX *m, int unit)
{
	int e[4][3];
	int t[4];
	int radius;
	int size;
	int shift;
	int value;
	int i;
	int j;

	// 箱ごと画面の外にあるものは、飛ばす。数が大きくなりすぎるのも、ここで防ぐ
	radius = RADIUS(unit);
	t[3] = -m->t[2];
	if ((t[3] + radius < gHuzx3d.nearZ) || (t[3] - radius > gHuzx3d.farZ)) {
		return (0);
	}
	size = (radius * gHuzx3d.lensX) >> LENS_X_BITS;
	for (i = 0; i < 2; i++) {
		t[i] = (m->t[i] * gHuzx3d.lensX) >> LENS_X_BITS;
		if (Abs(t[i]) > t[3] + radius + size) {
			return (0);
		}
	}
	t[2] = ((m->t[2] + gHuzx3d.nearZ) * gHuzx3d.lensZ) >> LENS_Z_BITS;

	for (j = 0; j < 3; j++) {
		e[0][j] = (((m->m[0][j] * unit) >> (ONE_BITS - FINE_BITS)) * gHuzx3d.lensX) >> LENS_X_BITS;
		e[1][j] = (((m->m[1][j] * unit) >> (ONE_BITS - FINE_BITS)) * gHuzx3d.lensX) >> LENS_X_BITS;
		value = (m->m[2][j] * unit) >> (ONE_BITS - FINE_BITS);
		e[2][j] = (value * gHuzx3d.lensZ) >> LENS_Z_BITS;
		e[3][j] = -value;
	}

	// 一番大きくなる頂点でも、あふれないところまで縮める
	value = 0;
	for (i = 0; i < 4; i++) {
		if (Abs(t[i]) > value) {
			value = Abs(t[i]);
		}
	}
	value = (value + ((size > radius) ? size : radius)) << FINE_BITS;
	for (shift = 0; (value >> shift) > REGISTER_MAX; shift++) {
		;
	}

	*p++ = AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_OBJECT_MATRIX, 16);
	for (i = 0; i < 4; i++) {
		*p++ = e[i][0] >> shift;
		*p++ = e[i][1] >> shift;
		*p++ = e[i][2] >> shift;
		*p++ = (t[i] << FINE_BITS) >> shift;
	}
	return (1);
}
//--------------------------------------------------------------------------------------------------
// PutNormal
// Desc		: 法線の行列のコマンドを作る
// Param	: 書くところ
//			: カメラから見た、ボーンの向き
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void PutNormal(unsigned short *p, const HUZX3DMATRIX *m)
{
	int i;
	int j;

	*p++ = AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_NORMAL_MATRIX, 9);
	for (i = 0; i < 3; i++) {
		for (j = 0; j < 3; j++) {
			*p++ = ToFixed(m->m[i][j]);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// SendLights
// Desc		: 光を送る。向きは、カメラから見た向きにする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SendLights(void)
{
	unsigned short command[LIGHT_WORDS];
	unsigned short *p;
	const HUZX3DLIGHT *light;
	const int *d;
	const int *row;
	int i;
	int j;

	p = command;
	for (i = 0; i < 2; i++) {
		light = &gHuzx3d.lights[i];
		d = light->direction;
		*p++ = AURORA_COMMAND(AURORA_CMD_WRITE_TE | ((i == 0) ? AURORA_TE_LIGHT1 : AURORA_TE_LIGHT2), 3);
		for (j = 0; j < 3; j++) {
			row = gHuzx3d.view.m[j];
			*p++ = ToFixed(light->isScreen ? d[j] : ((row[0] * d[0] + row[1] * d[1] + row[2] * d[2]) >> ONE_BITS));
		}
	}
	*p++ = AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_LIGHT_RATE, 5);
	*p++ = ToFixed(gHuzx3d.ambient);
	*p++ = ToFixed(gHuzx3d.lights[0].diffuse);
	*p++ = ToFixed(gHuzx3d.lights[1].diffuse);
	*p++ = ToFixed(gHuzx3d.lights[0].specular);
	*p++ = ToFixed(gHuzx3d.lights[1].specular);
	huzx3dSend(command, LIGHT_WORDS);
}
//--------------------------------------------------------------------------------------------------
// SendMode
// Desc		: 網目と、裏向きの面を描くかどうかを決める。今と同じなら、何も送らない
// Param	: 4x4 ドットのうち、描かない所のビット。0 なら網目なし
//			: 0 以外なら、裏向きの面も描く
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SendMode(int holes, int isTwoSided)
{
	unsigned short command[MODE_WORDS];
	int control;

	if ((holes == gHuzx3d.holes) && (isTwoSided == gHuzx3d.isTwoSided)) {
		return;
	}
	gHuzx3d.holes = holes;
	gHuzx3d.isTwoSided = isTwoSided;
	control = TE_CONTROL;
	if (holes == 0) {
		control |= AURORA_TE_MESH_OFF;
	}
	if (!isTwoSided) {
		control |= AURORA_TE_CULL_BACK;
	}
	command[0] = AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_MESH, 1);
	command[1] = ~holes;
	command[2] = AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_CONTROL, 1);
	command[3] = control;
	huzx3dSend(command, MODE_WORDS);
}
//--------------------------------------------------------------------------------------------------
// SendMaterial
// Desc		: 材質を送る
// Param	: 材質
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void SendMaterial(const HUZX3DMATERIAL *material)
{
	unsigned short command[MATERIAL_WORDS];

	command[0] = AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_TEXTURE, 1);
	command[1] = material->bank;
	command[2] = AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_TEXTURE_OFFSET, 2);
	command[3] = 0;
	command[4] = material->offset;
	command[5] = AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_DEFAULT_COLOR, 1);
	command[6] = material->color;
	huzx3dSend(command, MATERIAL_WORDS);
	SendMode(material->holes, material->isTwoSided);
}
//--------------------------------------------------------------------------------------------------
// huzx3dGetMatrix
// Desc		: ボーンの行列のコマンドをもらう。1回の huzx3dRender の間に、同じものを2回計算しない
// Param	: モデル
//			: ボーンの番号
// Return	: コマンド（MODEL_WORDS）。0 は、画面の外
//--------------------------------------------------------------------------------------------------
const unsigned short *huzx3dGetMatrix(HUZX3DMODEL *model, int bone)
{
	MATRIX *matrix;
	HUZX3DMATRIX m;

	matrix = &model->matrices[bone];
	if (matrix->state == MATRIX_NONE) {
		matrix->state = MATRIX_OUT;
		huzx3dMatrixMultiply(&m, &model->base, &model->pose[bone]);
		if (PutMatrix(matrix->command, &m, model->mesh->unit)) {
			PutNormal(matrix->command + MATRIX_WORDS, &m);
			matrix->state = MATRIX_READY;
		}
	}
	return ((matrix->state == MATRIX_READY) ? matrix->command : 0);
}
//--------------------------------------------------------------------------------------------------
// PrepareModel
// Desc		: 描く準備をする
// Param	: モデル
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void PrepareModel(HUZX3DMODEL *model)
{
	int i;

	huzx3dMatrixMultiply(&model->base, &gHuzx3d.view, &model->world);
	for (i = 0; i < model->mesh->boneCount; i++) {
		model->matrices[i].state = MATRIX_NONE;
	}
}
//--------------------------------------------------------------------------------------------------
// StartDraw
// Desc		: モデルを描き始める。行列も材質も、まだ送っていない
// Param	: 描いているモデル
//			: モデル
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void StartDraw(DRAW *draw, HUZX3DMODEL *model)
{
	draw->model = model;
	draw->bone = -1;
	draw->matrix = 0;
	draw->material = 0;
}
//--------------------------------------------------------------------------------------------------
// DrawPart
// Desc		: 部品を1つ描く。行列と材質は、前の部品と違うときだけ送る
// Param	: 描いているモデル
//			: 部品
//			: コマンドの列の、バンク
//			: コマンドの列の、アドレス
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawPart(DRAW *draw, const PART *part, int bank, int address)
{
	const HUZX3DMATERIAL *material;

	material = draw->model->materials[part->material];
	if ((material == 0) && !draw->model->isMask) {
		return;
	}
	if (part->bone != draw->bone) {
		// 前の部品を待つのは、計算してから。描いている間に、CPU が次の計算をする
		draw->bone = part->bone;
		draw->matrix = huzx3dGetMatrix(draw->model, part->bone);
		if (draw->matrix != 0) {
			huzx3dSend(draw->matrix, MODEL_WORDS);
		}
	}
	if (draw->matrix == 0) {
		return;
	}
	if (material == 0) {					// 奥行きだけのモデル。前の材質の網目などを残さない
		SendMode(0, 0);
	}
	else if (material != draw->material) {
		draw->material = material;
		SendMaterial(material);
	}
	huzx3dSend(0, 0);
	aurora_run_command(bank, address, part->words);
	gHuzx3d.runBank = bank;
	gHuzx3d.isDrawing = 1;
}
//--------------------------------------------------------------------------------------------------
// DrawParts
// Desc		: 部品を、続けて描く
// Param	: モデル
//			: 最初の部品の番号
//			: 最後の部品の番号 + 1
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawParts(HUZX3DMODEL *model, int from, int to)
{
	DRAW draw;
	const PART *part;
	int i;

	StartDraw(&draw, model);
	for (i = from; i < to; i++) {
		part = &model->mesh->parts[i];
		DrawPart(&draw, part, part->bank, part->address);
	}
}
//--------------------------------------------------------------------------------------------------
// DrawJoint
// Desc		: 2つ以上のボーンにまたがる三角形を描く
// Param	: モデル
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawJoint(HUZX3DMODEL *model)
{
	DRAW draw;
	const JOINT *joint;
	const PART *part;
	int i;

	joint = model->mesh->joint;
	if (joint == 0) {
		return;
	}
	huzx3dFinishJoint(model);
	StartDraw(&draw, model);
	for (i = 0; i < joint->partCount; i++) {
		part = &joint->parts[i];
		DrawPart(&draw, part, model->jointBank, model->jointAddress[model->jointNo] + part->address * 2);
	}
}
//--------------------------------------------------------------------------------------------------
// DrawMasks
// Desc		: 奥行きだけを書くモデルを、先に全部描く。色を書かない所は、描いていないのと同じ扱いになるので、下の画面が見える
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawMasks(void)
{
	static const unsigned short sDepthOnly[] = { AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_TARGET, 1), AURORA_PE_WRITE_Z };
	static const unsigned short sBoth[] = { AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_TARGET, 1), AURORA_PE_WRITE_COLOR | AURORA_PE_WRITE_Z };
	HUZX3DMODEL *model;
	int isAny;
	int i;

	isAny = 0;
	for (i = 0; i < gHuzx3d.orderCount; i++) {
		model = gHuzx3d.orders[i];
		if (!model->isMask) {
			continue;
		}
		if (!isAny) {
			huzx3dSend(sDepthOnly, WORDS(sDepthOnly));
			isAny = 1;
		}
		DrawParts(model, 0, model->mesh->partCount);
		DrawJoint(model);
	}
	if (isAny) {
		huzx3dSend(sBoth, WORDS(sBoth));
	}
}
//--------------------------------------------------------------------------------------------------
// huzx3dRender
// Desc		: 並べたモデルを描いて、並びを空にする。前の画面の切り替えが終わっていなければ、待つ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dRender(void)
{
	int i;

	for (i = 0; i < gHuzx3d.orderCount; i++) {
		PrepareModel(gHuzx3d.orders[i]);
	}
	huzx3dStartJoint();
	gHuzx3d.isWorking = 1;					// ここから、HuC6273 を待つ間に、またがる三角形の計算を進める
	huzx3dWait();
	SendLights();
	DrawMasks();
	for (i = 0; i < gHuzx3d.orderCount; i++) {
		if (!gHuzx3d.orders[i]->isMask) {
			DrawParts(gHuzx3d.orders[i], 0, gHuzx3d.orders[i]->mesh->firstCount);
		}
	}
	// ここまでの部品を描く間に、またがる三角形の計算は、だいたい終わっている
	for (i = 0; i < gHuzx3d.orderCount; i++) {
		if (!gHuzx3d.orders[i]->isMask) {
			DrawJoint(gHuzx3d.orders[i]);
		}
	}
	// 大きい部品は、最後に残しておく。HuC6273 が描いている間に、アプリは次のフレームの計算を始められる
	for (i = 0; i < gHuzx3d.orderCount; i++) {
		if (!gHuzx3d.orders[i]->isMask) {
			DrawParts(gHuzx3d.orders[i], gHuzx3d.orders[i]->mesh->firstCount, gHuzx3d.orders[i]->mesh->partCount);
		}
	}
	gHuzx3d.isWorking = 0;
	gHuzx3d.orderCount = 0;
}
//--------------------------------------------------------------------------------------------------
// huzx3dPresent
// Desc		: 描き終わったら、帰線期間に画面を切り替えるように頼む。終わるのは待たない
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dPresent(void)
{
	if (gHuzx3d.isFlipping) {
		huzx3dWait();
	}
	// 動いている列があっても、もう1つまでなら、頼んでおける。前の列が終わると、HuC6273 が続けて動かす
	aurora_run_command(gHuzx3d.flipBank, gHuzx3d.flipAddress, gHuzx3d.flipWords);
	gHuzx3d.isFlipping = 1;
}
