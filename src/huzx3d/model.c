//--------------------------------------------------------------------------------------------------
// File		: model.c
// Desc		: モデル。modelconv が作る .amdl
//			: 部品は、初めからコマンドの列になっている。なので、テクスチャのメモリに、そのまま置くだけでよい
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "x3d.h"

// 見出し（16bit ずつ数えた場所）。並びは、huz-c62tool の README の「.amdl」
#define	AMDL_BONES			(2)
#define	AMDL_MATERIALS		(3)
#define	AMDL_PARTS			(4)
#define	AMDL_JOINTS			(5)				// またがる三角形の部品の数
#define	AMDL_UNIT			(8)
#define	AMDL_NAMES			(10)
#define	AMDL_BONE_TOP		(12)
#define	MATERIAL_WORDS		(4)
#define	PART_WORDS			(6)

#define	QUAT_BITS			(15)
#define	LAST_WORDS			(1024)			// 最後に描く部品の、コマンドの長さの下限。短いと、描いている間に CPU が進められない

static int PutLargestLast(PART *parts, int count);
static MESH *FindMesh(const unsigned short *file);
static MESH *CreateMesh(const unsigned short *file);
static int IsSameName(const char *a, const char *b);

//--------------------------------------------------------------------------------------------------
// huzx3dReadInt
// Desc		: ファイルの中の、4バイトの数を読む
// Param	: 場所
// Return	: 数
//--------------------------------------------------------------------------------------------------
int huzx3dReadInt(const unsigned short *p)
{
	return (p[0] | (p[1] << 16));
}
//--------------------------------------------------------------------------------------------------
// huzx3dReadBone
// Desc		: ファイルの中の、ボーンの休みの姿勢を読む
// Param	: 出力先
//			: ファイルの中のボーン
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dReadBone(POSE *out, const unsigned short *bone)
{
	int i;

	for (i = 0; i < 4; i++) {
		out->q[i] = bone[BONE_ROTATE + i];
	}
	for (i = 0; i < 3; i++) {
		out->t[i] = huzx3dReadInt(bone + BONE_MOVE + i * 2) >> (FILE_METER_BITS - ONE_BITS);
	}
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetLocal
// Desc		: 姿勢を、行列にする
// Param	: 出力先
//			: 姿勢
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetLocal(HUZX3DMATRIX *out, const POSE *pose)
{
	int x;
	int y;
	int z;
	int w;

	x = pose->q[0];
	y = pose->q[1];
	z = pose->q[2];
	w = pose->q[3];
	out->m[0][0] = HUZX3D_ONE - ((y * y + z * z) >> (QUAT_BITS * 2 - ONE_BITS - 1));
	out->m[0][1] = (x * y - z * w) >> (QUAT_BITS * 2 - ONE_BITS - 1);
	out->m[0][2] = (x * z + y * w) >> (QUAT_BITS * 2 - ONE_BITS - 1);
	out->m[1][0] = (x * y + z * w) >> (QUAT_BITS * 2 - ONE_BITS - 1);
	out->m[1][1] = HUZX3D_ONE - ((x * x + z * z) >> (QUAT_BITS * 2 - ONE_BITS - 1));
	out->m[1][2] = (y * z - x * w) >> (QUAT_BITS * 2 - ONE_BITS - 1);
	out->m[2][0] = (x * z - y * w) >> (QUAT_BITS * 2 - ONE_BITS - 1);
	out->m[2][1] = (y * z + x * w) >> (QUAT_BITS * 2 - ONE_BITS - 1);
	out->m[2][2] = HUZX3D_ONE - ((x * x + y * y) >> (QUAT_BITS * 2 - ONE_BITS - 1));
	out->t[0] = pose->t[0];
	out->t[1] = pose->t[1];
	out->t[2] = pose->t[2];
}
//--------------------------------------------------------------------------------------------------
// huzx3dUpdatePose
// Desc		: 全部のボーンの、モデルの中での姿勢を求める。親は、必ず先に出てくる
// Param	: モデル
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dUpdatePose(HUZX3DMODEL *model)
{
	const unsigned short *bone;
	int parent;
	int i;

	bone = model->mesh->bones;
	for (i = 0; i < model->mesh->boneCount; i++) {
		parent = (short)bone[BONE_PARENT];
		if (parent < 0) {
			model->pose[i] = model->local[i];
		}
		else {
			huzx3dMatrixMultiply(&model->pose[i], &model->pose[parent], &model->local[i]);
		}
		bone += BONE_WORDS;
	}
	model->isJointOld = 1;
}
//--------------------------------------------------------------------------------------------------
// PutLargestLast
// Desc		: 一番大きい部品を、最後に並べる。小さいものしかなければ、並べ替えない
// Param	: 部品
//			: 数
// Return	: 先に描く部品の数
//--------------------------------------------------------------------------------------------------
static int PutLargestLast(PART *parts, int count)
{
	PART largest;
	int no;
	int i;

	if (count == 0) {
		return (0);
	}
	no = 0;
	for (i = 1; i < count; i++) {
		if (parts[i].words > parts[no].words) {
			no = i;
		}
	}
	if (parts[no].words < LAST_WORDS) {
		return (count);
	}
	largest = parts[no];
	for (i = no; i < count - 1; i++) {
		parts[i] = parts[i + 1];
	}
	parts[count - 1] = largest;
	return (count - 1);
}
//--------------------------------------------------------------------------------------------------
// huzx3dAllocCommand
// Desc		: テクスチャのメモリに、コマンドの列を置く場所をもらう。2つのバンクにまたがらないように詰める
// Param	: ワード数
//			: バンクの出力先
//			: アドレスの出力先
// Return	: 0。空きがなければ -1
//--------------------------------------------------------------------------------------------------
int huzx3dAllocCommand(int words, int *bank, int *address)
{
	if (words * 2 > BANK_BYTES) {
		return (-1);
	}
	if ((gHuzx3d.commandBank < 0) || (gHuzx3d.commandAddress + words * 2 > BANK_BYTES)) {
		if (gHuzx3d.bankNext >= BANK_COUNT) {
			return (-1);
		}
		gHuzx3d.commandBank = gHuzx3d.bankNext++;
		gHuzx3d.commandAddress = 0;
	}
	*bank = gHuzx3d.commandBank;
	*address = gHuzx3d.commandAddress;
	gHuzx3d.commandAddress += words * 2;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// FindMesh
// Desc		: もう置いてある形を探す
// Param	: ファイル
// Return	: 形。なければ 0
//--------------------------------------------------------------------------------------------------
static MESH *FindMesh(const unsigned short *file)
{
	MESH *mesh;

	for (mesh = gHuzx3d.meshes; mesh != 0; mesh = mesh->next) {
		if (mesh->file == file) {
			break;
		}
	}
	return (mesh);
}
//--------------------------------------------------------------------------------------------------
// CreateMesh
// Desc		: 形を作る。コマンドの列を、テクスチャのメモリに置く
// Param	: ファイル
// Return	: 形。空きがなければ 0
//--------------------------------------------------------------------------------------------------
static MESH *CreateMesh(const unsigned short *file)
{
	const unsigned short *p;
	const unsigned short *commands;
	MESH *mesh;
	PART *part;
	int total;
	int i;

	mesh = (MESH *)huzx3dAlloc(sizeof(MESH));
	if (mesh == 0) {
		return (0);
	}
	mesh->file = file;
	mesh->unit = huzx3dReadInt(file + AMDL_UNIT) >> (FILE_METER_BITS - ONE_BITS);
	mesh->boneCount = file[AMDL_BONES];
	mesh->materialCount = file[AMDL_MATERIALS];
	mesh->partCount = file[AMDL_PARTS];
	mesh->bones = file + AMDL_BONE_TOP;
	i = huzx3dReadInt(file + AMDL_NAMES);
	mesh->names = (i != 0) ? ((const char *)file + i) : 0;
	mesh->parts = (PART *)huzx3dAlloc(mesh->partCount * sizeof(PART));
	if (mesh->parts == 0) {
		return (0);
	}

	total = 0;
	huzx3dWait();
	p = mesh->bones + mesh->boneCount * BONE_WORDS + mesh->materialCount * MATERIAL_WORDS;
	commands = p + mesh->partCount * PART_WORDS;
	for (i = 0; i < mesh->partCount; i++) {
		part = &mesh->parts[i];
		part->bone = p[0];
		part->material = p[1];
		part->words = huzx3dReadInt(p + 4);
		if (huzx3dAllocCommand(part->words, &part->bank, &part->address) < 0) {
			return (0);
		}
		aurora_write_texture_packed(part->bank, part->address, commands + huzx3dReadInt(p + 2), part->words);
		total += part->words;
		p += PART_WORDS;
	}
	mesh->firstCount = PutLargestLast(mesh->parts, mesh->partCount);
	if ((file[AMDL_JOINTS] != 0) && (huzx3dLoadJoint(mesh, commands + ((total + 1) & ~1)) < 0)) {	// 4バイトの境目から始まる
		return (0);
	}
	mesh->next = gHuzx3d.meshes;
	gHuzx3d.meshes = mesh;
	return (mesh);
}
//--------------------------------------------------------------------------------------------------
// huzx3dCreateModel
// Desc		: モデルを作る。休みの姿勢で、世界の真ん中に置く。材質は付いていない
// Param	: .amdl
// Return	: モデル。空きがなければ 0
//--------------------------------------------------------------------------------------------------
HUZX3DMODEL *huzx3dCreateModel(const unsigned short *amdl)
{
	HUZX3DMODEL *model;
	MESH *mesh;
	POSE pose;
	int i;

	mesh = FindMesh(amdl);
	if (mesh == 0) {
		mesh = CreateMesh(amdl);
		if (mesh == 0) {
			return (0);
		}
	}
	model = (HUZX3DMODEL *)huzx3dAlloc(sizeof(HUZX3DMODEL));
	if (model == 0) {
		return (0);
	}
	model->mesh = mesh;
	model->materials = (HUZX3DMATERIAL **)huzx3dAlloc(mesh->materialCount * sizeof(HUZX3DMATERIAL *));
	model->local = (HUZX3DMATRIX *)huzx3dAlloc(mesh->boneCount * sizeof(HUZX3DMATRIX));
	model->pose = (HUZX3DMATRIX *)huzx3dAlloc(mesh->boneCount * sizeof(HUZX3DMATRIX));
	model->matrices = (MATRIX *)huzx3dAlloc(mesh->boneCount * sizeof(MATRIX));
	if ((model->materials == 0) || (model->local == 0) || (model->pose == 0) || (model->matrices == 0)) {
		return (0);
	}
	if ((mesh->joint != 0) && (huzx3dCreateJoint(model) < 0)) {
		return (0);
	}
	huzx3dMatrixIdentity(&model->world);
	for (i = 0; i < mesh->boneCount; i++) {
		huzx3dReadBone(&pose, mesh->bones + i * BONE_WORDS);
		huzx3dSetLocal(&model->local[i], &pose);
	}
	huzx3dUpdatePose(model);
	return (model);
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetMaterial
// Desc		: 材質を付ける。付いていないところは描かない
// Param	: モデル
//			: modelconv が表示する材質の番号
//			: 材質
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetMaterial(HUZX3DMODEL *model, int no, HUZX3DMATERIAL *material)
{
	model->materials[no] = material;
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetWorld
// Desc		: 置く場所と向きを決める
// Param	: モデル
//			: 行列（写すので、あとで変えてもよい）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetWorld(HUZX3DMODEL *model, const HUZX3DMATRIX *world)
{
	model->world = *world;
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetMask
// Desc		: 奥行きだけを書くモデルにする
// Param	: モデル
//			: 0 以外なら、奥行きだけ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetMask(HUZX3DMODEL *model, int isMask)
{
	model->isMask = isMask;
}
//--------------------------------------------------------------------------------------------------
// IsSameName
// Desc		: 名前が同じかを調べる
// Param	: 名前
//			: 名前
// Return	: 1 なら同じ
//--------------------------------------------------------------------------------------------------
static int IsSameName(const char *a, const char *b)
{
	while ((*a == *b) && (*a != '\0')) {
		a++;
		b++;
	}
	return (*a == *b);
}
//--------------------------------------------------------------------------------------------------
// huzx3dGetBone
// Desc		: ボーンを名前で探す。遅いので、始めに1回だけ呼んで、番号を覚えておく
// Param	: モデル
//			: 名前
// Return	: 番号。なければ -1
//--------------------------------------------------------------------------------------------------
int huzx3dGetBone(const HUZX3DMODEL *model, const char *name)
{
	const MESH *mesh;
	int i;

	mesh = model->mesh;
	if (mesh->names != 0) {
		for (i = 0; i < mesh->boneCount; i++) {
			if (IsSameName(mesh->names + mesh->bones[i * BONE_WORDS + BONE_NAME], name)) {
				return (i);
			}
		}
	}
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// huzx3dGetBoneMatrix
// Desc		: 世界の中での、ボーンの向きと位置を求める。姿勢は、最後の huzx3dAdvance のもの
// Param	: モデル
//			: ボーンの番号
//			: 出力先
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dGetBoneMatrix(const HUZX3DMODEL *model, int bone, HUZX3DMATRIX *out)
{
	huzx3dMatrixMultiply(out, &model->world, &model->pose[bone]);
}
