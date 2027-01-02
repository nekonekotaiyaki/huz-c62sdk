//--------------------------------------------------------------------------------------------------
// File		: joint.c
// Desc		: 2つ以上のボーンにまたがる三角形。ひざやひじ、髪の付け根など
//			: 頂点は、どれも1つのボーンに付いている。部品と同じボーンで動かすので、部品との間に隙間ができない
//			: 計算は、少しずつに分けてある。HuC6273 がほかの部品を描き終わるのを待つ間に進める
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "x3d.h"

// 見出し（16bit ずつ数えた場所）。並びは、huz-c62tool の README の「.amdl」
#define	JOINT_VERTICES		(0)
#define	JOINT_GROUPS		(1)
#define	JOINT_WORDS			(2)
#define	JOINT_HEAD			(4)
#define	PART_WORDS			(6)
#define	GROUP_WORDS			(4)
#define	VERTEX_WORDS		(6)
#define	GROUP_BASE			(0)
#define	GROUP_BONE			(1)
#define	GROUP_COUNT			(2)

#define	AMDL_JOINTS			(5)
#define	COORDINATE_BITS		(15)			// 座標の 1.0 が 32768
#define	NORMAL_SHIFT		(9)				// 法線は、誤差で 1.0 を超えないように、512 分の 1 だけ短くする
#define	STEP_VERTICES		(8)				// 1回に動かす頂点の数。多いと、描き終わったのに気づくのが遅れる

// 途中まで進んだ計算
typedef struct _WORK {
	int						order;			// 何番目に描くモデルか
	HUZX3DMODEL				*model;			// 0 なら、次のモデルを探すところから
	const unsigned short	*group;
	int						groupLeft;		// 残りの組の数
	int						count;			// 組の中で、残りの頂点の数。0 なら、次の組へ
	const short				*in;
	const unsigned short	*place;
	HUZX3DMATRIX			m;				// 付いているボーンから、部品のボーンへ。t は、頂点の座標の長さ
} WORK;

static WORK sWork;

static int CanWrite(const HUZX3DMODEL *model);
static int FindModel(void);
static void StartGroup(void);
static void MoveVertices(int count);

//--------------------------------------------------------------------------------------------------
// huzx3dLoadJoint
// Desc		: ファイルの中の、またがる三角形を使えるようにする
// Param	: 形。joint に入れる
//			: またがる三角形の始まり
// Return	: 0。ヒープが足りなければ -1
//--------------------------------------------------------------------------------------------------
int huzx3dLoadJoint(MESH *mesh, const unsigned short *p)
{
	JOINT *joint;
	PART *part;
	const unsigned short *top;
	int i;

	joint = (JOINT *)huzx3dAlloc(sizeof(JOINT));
	if (joint == 0) {
		return (-1);
	}
	top = p;
	joint->groupCount = top[JOINT_GROUPS];
	joint->words = huzx3dReadInt(top + JOINT_WORDS);
	joint->moveRate = (1 << (COORDINATE_BITS + ONE_BITS)) / mesh->unit;
	joint->partCount = mesh->file[AMDL_JOINTS];
	joint->parts = (PART *)huzx3dAlloc(joint->partCount * sizeof(PART));
	if (joint->parts == 0) {
		return (-1);
	}
	p += JOINT_HEAD;
	for (i = 0; i < joint->partCount; i++) {
		part = &joint->parts[i];
		part->bone = p[0];
		part->material = p[1];
		part->address = huzx3dReadInt(p + 2);
		part->words = huzx3dReadInt(p + 4);
		p += PART_WORDS;
	}
	joint->groups = p;
	p += joint->groupCount * GROUP_WORDS;
	joint->vertices = (const short *)p;
	p += top[JOINT_VERTICES] * VERTEX_WORDS;
	joint->commands = p;
	joint->places = p + joint->words;
	mesh->joint = joint;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// huzx3dCreateJoint
// Desc		: モデル1つ分の、コマンドの列を置く
// Param	: モデル
// Return	: 0。空きがなければ -1
//--------------------------------------------------------------------------------------------------
int huzx3dCreateJoint(HUZX3DMODEL *model)
{
	const JOINT *joint;
	int address;
	int i;

	joint = model->mesh->joint;
	if (huzx3dAllocCommand(joint->words * 2, &model->jointBank, &address) < 0) {	// 2つとも、同じバンクに
		return (-1);
	}
	huzx3dWait();
	for (i = 0; i < 2; i++) {
		model->jointAddress[i] = address + i * joint->words * 2;
		aurora_write_texture_packed(model->jointBank, model->jointAddress[i], joint->commands, joint->words);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// huzx3dStartJoint
// Desc		: 並べたモデルの、計算を始める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dStartJoint(void)
{
	sWork.order = 0;
	sWork.model = 0;
}
//--------------------------------------------------------------------------------------------------
// CanWrite
// Desc		: 列を書き換えてもよいか調べる。書く先のバンクを選ぶレジスタは、コマンドの列を動かすときと同じものなので、動いている列や、頼んである列と、同じバンクのときだけ書く
// Param	: モデル
// Return	: 1 なら、よい
//--------------------------------------------------------------------------------------------------
static int CanWrite(const HUZX3DMODEL *model)
{
	if (gHuzx3d.isDrawing && (gHuzx3d.runBank != model->jointBank)) {
		return (0);
	}
	return (!gHuzx3d.isFlipping || (gHuzx3d.flipBank == model->jointBank));
}
//--------------------------------------------------------------------------------------------------
// FindModel
// Desc		: 次に計算するモデルを探す。画面の外のものと、姿勢が変わっていないものは、しなくてよい
// Param	: なし
// Return	: 0 なら、もうない
//--------------------------------------------------------------------------------------------------
static int FindModel(void)
{
	HUZX3DMODEL *model;
	const JOINT *joint;
	int i;

	while (sWork.order < gHuzx3d.orderCount) {
		model = gHuzx3d.orders[sWork.order++];
		joint = model->mesh->joint;
		if ((joint == 0) || !model->isJointOld) {
			continue;
		}
		for (i = 0; i < joint->partCount; i++) {
			if (huzx3dGetMatrix(model, joint->parts[i].bone) != 0) {
				sWork.model = model;
				sWork.group = joint->groups;
				sWork.groupLeft = joint->groupCount;
				sWork.count = 0;
				sWork.in = joint->vertices;
				sWork.place = joint->places;
				return (1);
			}
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// StartGroup
// Desc		: 次の組の行列を作る。部品のボーンの逆行列は、向きだけなので、縦と横を入れ替えればよい
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void StartGroup(void)
{
	const HUZX3DMATRIX *base;
	const HUZX3DMATRIX *bone;
	int m0;
	int m1;
	int m2;
	int t0;
	int t1;
	int t2;
	int i;

	base = &sWork.model->pose[sWork.group[GROUP_BASE]];
	bone = &sWork.model->pose[sWork.group[GROUP_BONE]];
	t0 = bone->t[0] - base->t[0];
	t1 = bone->t[1] - base->t[1];
	t2 = bone->t[2] - base->t[2];
	for (i = 0; i < 3; i++) {
		m0 = base->m[0][i];
		m1 = base->m[1][i];
		m2 = base->m[2][i];
		sWork.m.m[i][0] = (m0 * bone->m[0][0] + m1 * bone->m[1][0] + m2 * bone->m[2][0]) >> ONE_BITS;
		sWork.m.m[i][1] = (m0 * bone->m[0][1] + m1 * bone->m[1][1] + m2 * bone->m[2][1]) >> ONE_BITS;
		sWork.m.m[i][2] = (m0 * bone->m[0][2] + m1 * bone->m[1][2] + m2 * bone->m[2][2]) >> ONE_BITS;
		sWork.m.t[i] = (((m0 * t0 + m1 * t1 + m2 * t2) >> ONE_BITS) * sWork.model->mesh->joint->moveRate) >> ONE_BITS;
	}
	sWork.count = sWork.group[GROUP_COUNT];
	sWork.group += GROUP_WORDS;
	sWork.groupLeft--;
}
//--------------------------------------------------------------------------------------------------
// MoveVertices
// Desc		: 頂点を動かして、コマンドの列に書き込む
// Param	: 頂点の数
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MoveVertices(int count)
{
	short moved[STEP_VERTICES * VERTEX_WORDS];
	const short *p;
	const short *end;
	const unsigned short *place;
	const unsigned short *placeEnd;
	int bank;
	int address;
	short *q;
	int m0;
	int m1;
	int m2;
	int t;
	int n;
	int row;

	// X、Y、Z を1つずつ、全部の頂点にまとめて計算する。行列を読み直さずに済む
	end = sWork.in + count * VERTEX_WORDS;
	for (row = 0; row < 3; row++) {
		m0 = sWork.m.m[row][0];
		m1 = sWork.m.m[row][1];
		m2 = sWork.m.m[row][2];
		t = sWork.m.t[row];
		q = moved + row;
		for (p = sWork.in; p < end; p += VERTEX_WORDS) {
			q[0] = ((p[0] * m0 + p[1] * m1 + p[2] * m2) >> ONE_BITS) + t;
			n = p[3] * m0 + p[4] * m1 + p[5] * m2;
			q[3] = (n - (n >> NORMAL_SHIFT)) >> ONE_BITS;
			q += VERTEX_WORDS;
		}
	}
	sWork.in = end;

	// 同じ頂点を、いくつかの帯が使っている
	bank = sWork.model->jointBank;
	address = sWork.model->jointAddress[sWork.model->jointNo ^ 1];
	place = sWork.place;
	end = moved + count * VERTEX_WORDS;
	for (p = moved; p < end; p += VERTEX_WORDS) {
		placeEnd = place + 1 + place[0];
		for (place++; place < placeEnd; place++) {
			aurora_write_texture_packed(bank, address + *place * 2, (const unsigned short *)p, VERTEX_WORDS);
		}
	}
	sWork.place = place;
}
//--------------------------------------------------------------------------------------------------
// huzx3dWorkJoint
// Desc		: 計算を、少しだけ進める
// Param	: なし
// Return	: 0 なら、全部終わっている
//--------------------------------------------------------------------------------------------------
int huzx3dWorkJoint(void)
{
	int count;

	if ((sWork.model == 0) && !FindModel()) {
		return (0);
	}
	if (sWork.count == 0) {
		StartGroup();
		return (1);
	}
	if (!CanWrite(sWork.model)) {
		return (1);							// 動いている列が終わってから
	}
	count = (sWork.count < STEP_VERTICES) ? sWork.count : STEP_VERTICES;
	MoveVertices(count);
	sWork.count -= count;
	if ((sWork.count == 0) && (sWork.groupLeft == 0)) {
		sWork.model->isJointOld = 0;
		sWork.model->jointNo ^= 1;
		sWork.model = 0;
	}
	return (1);
}
//--------------------------------------------------------------------------------------------------
// huzx3dFinishJoint
// Desc		: モデルの計算が途中なら、終わらせる
// Param	: モデル
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dFinishJoint(HUZX3DMODEL *model)
{
	while (model->isJointOld) {
		if (!CanWrite(model)) {
			huzx3dSend(0, 0);
		}
		if (!huzx3dWorkJoint()) {
			break;							// 全部、画面の外
		}
	}
}
