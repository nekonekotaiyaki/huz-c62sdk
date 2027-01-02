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

#define	MATRIX_WORDS		(17)
#define	NORMAL_WORDS		(10)
#define	LIGHT_WORDS			(4 + 4 + 6)
#define	MATERIAL_WORDS		(2 + 3 + 2)

// ここまでの 3D を描き終わったら、画面を切り替える。終わったら知らせる（AURORA_IRQ_PE_SYNC）
// 切り替えと消去が終わるまで待たされるのは、次に FRAME_CONTROL を書くとき。だから、何もしない FRAME_CONTROL を
// 1つ挟んでから、知らせを頼む <Appendix A>
static const unsigned short sFlip[] = {
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_FRAME_CONTROL, 1),
		AURORA_PE_SWAP | AURORA_PE_SHOW_OTHER | AURORA_PE_SWAP_VBLANK,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_FRAME_CONTROL, 1),
		0,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CONTROL, 1),
		PE_CONTROL | AURORA_PE_SYNC,
};

// 始めの光。huz-AME と同じ、左上の手前から1つ
static const HUZX3DLIGHT sLight = { { -1884, 2458, 2683 }, 2048, 1024, 1 };

static int Abs(int value);
static int ToFixed(int value);
static int PutMatrix(unsigned short *p, const HUZX3DMATRIX *m, int unit);
static void PutNormal(unsigned short *p, const HUZX3DMATRIX *m);
static void SendLights(void);
static void SendMaterial(const HUZX3DMATERIAL *material);
static void DrawModel(const HUZX3DMODEL *model);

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
}
//--------------------------------------------------------------------------------------------------
// DrawModel
// Desc		: モデルを1つ描く
// Param	: モデル
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void DrawModel(const HUZX3DMODEL *model)
{
	unsigned short command[MATRIX_WORDS + NORMAL_WORDS];
	const HUZX3DMATERIAL *material;
	const HUZX3DMATERIAL *last;
	const PART *part;
	HUZX3DMATRIX base;
	HUZX3DMATRIX m;
	int isVisible;
	int bone;
	int i;

	huzx3dMatrixMultiply(&base, &gHuzx3d.view, &model->world);
	last = 0;
	bone = -1;
	isVisible = 0;
	part = model->mesh->parts;
	for (i = 0; i < model->mesh->partCount; i++, part++) {
		material = model->materials[part->material];
		if (material == 0) {
			continue;
		}
		if (part->bone != bone) {			// 同じボーンの部品は、続いている
			bone = part->bone;
			huzx3dMatrixMultiply(&m, &base, &model->pose[bone]);
			isVisible = PutMatrix(command, &m, model->mesh->unit);
			if (isVisible) {
				// 前の部品を待つのは、計算してから。描いている間に、CPU が次の計算をする
				PutNormal(command + MATRIX_WORDS, &m);
				huzx3dSend(command, MATRIX_WORDS + NORMAL_WORDS);
			}
		}
		if (!isVisible) {
			continue;
		}
		if (material != last) {
			last = material;
			SendMaterial(material);
		}
		huzx3dSend(0, 0);
		aurora_run_command(part->bank, part->address, part->words);
		gHuzx3d.isDrawing = 1;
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

	huzx3dWait();
	SendLights();
	for (i = 0; i < gHuzx3d.orderCount; i++) {
		DrawModel(gHuzx3d.orders[i]);
	}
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
	huzx3dSend(sFlip, WORDS(sFlip));
	gHuzx3d.isFlipping = 1;
}
