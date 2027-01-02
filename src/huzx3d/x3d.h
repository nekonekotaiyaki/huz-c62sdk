//--------------------------------------------------------------------------------------------------
// File		: x3d.h
// Desc		: huzx3d の中だけで使うもの
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZX3D_X3D_H__
#define	__HUZX3D_X3D_H__

#include <huz/aurora.h>
#include <huzx/huzx3d.h>

#define	ONE_BITS			(12)
#define	FILE_METER_BITS		(16)			// ファイルの中の長さ。1m が 65536
#define	FILE_HEAD_WORDS		(8)				// 見出し。ここから中身
#define	MATRIX_WORDS		(17)			// 座標の行列のコマンド
#define	NORMAL_WORDS		(10)			// 法線の行列のコマンド
#define	MODEL_WORDS			(MATRIX_WORDS + NORMAL_WORDS)
#define	TE_CONTROL			(AURORA_TE_IC_MODE | AURORA_TE_LIGHT_ON | AURORA_TE_SPECULAR_ON)	// 網目なしなら AURORA_TE_MESH_OFF、片面なら AURORA_TE_CULL_BACK を足す
#define	WORDS(array)		(sizeof(array) / sizeof((array)[0]))

// 明るさは、光の計算で決める。絵には、色の番号だけが入っている
#define	PE_CONTROL			(AURORA_PE_TEXTURE_LIGHT | AURORA_PE_TEXTURE_LIGHT_MODE)

// テクスチャのメモリのバンクの数
// 【CAUTION】PC-FXGA と同じ 16 とした。AURORA_CONFIG から求める方法は、確かめていない
#define	BANK_COUNT			(16)
#define	BANK_BYTES			(0x10000)
#define	BANK_LINES			(256)

struct _HUZX3DMATERIAL {
	int		bank;
	int		offset;							// 絵の、バンクの中での縦の位置
	int		color;							// 光の計算をする色。明るさは最大
	int		holes;							// 網目の、描かない所。0 なら網目なし
	int		isTwoSided;						// 裏向きの面も描く
};

// 部品。コマンドの列は、テクスチャのメモリに置いてある
typedef struct _PART {
	short	bone;
	short	material;
	int		bank;
	int		address;
	int		words;
} PART;

// ボーンの行列のコマンド
typedef struct _MATRIX {
	unsigned short	command[MODEL_WORDS];
	short			state;					// MATRIX_*
} MATRIX;
#define	MATRIX_NONE			(0)				// まだ計算していない
#define	MATRIX_OUT			(1)				// 画面の外
#define	MATRIX_READY		(2)

// 2つ以上のボーンにまたがる三角形。HuC6273 は帯の途中で行列を替えられない。部品のボーンと違うボーンに付いた頂点だけを、CPU で動かす
typedef struct _JOINT {
	PART					*parts;			// address は、列の先頭からのワード数
	const unsigned short	*groups;		// 部品のボーン、付いているボーン、頂点の数
	const short				*vertices;		// 付いているボーンから見た x y z nx ny nz。組の順
	const unsigned short	*places;		// 頂点ごとに、書く所の数と、列の何語目か
	const unsigned short	*commands;		// コマンドの列。休みの姿勢の座標が入っている。テクスチャのメモリに置いて、動いた所だけを書き換える
	int						partCount;
	int						groupCount;
	int						words;			// コマンドの列の長さ
	int						moveRate;		// 長さを、頂点の座標に直す倍率（1.0 が 4096）
} JOINT;

// 形。同じファイルから作ったモデルは、これを一緒に使う
typedef struct _MESH {
	struct _MESH			*next;
	const unsigned short	*file;
	const unsigned short	*bones;			// ファイルの中の、ボーンの並び
	const char				*names;			// 0 なら、名前がない
	int						unit;			// 頂点の座標の 1.0 の長さ
	int						boneCount;
	int						materialCount;
	int						partCount;
	PART					*parts;
	int						firstCount;		// 先に描く部品の数。残りの1つは、一番大きい部品
	JOINT					*joint;			// 0 なら、またがる三角形はない
} MESH;

struct _HUZX3DMODEL {
	const MESH		*mesh;
	HUZX3DMATERIAL	**materials;
	HUZX3DMATRIX	world;
	HUZX3DMATRIX	*local;					// 親から見た姿勢
	HUZX3DMATRIX	*pose;					// モデルの中での姿勢

	int				isMask;					// 奥行きだけを書く
	HUZX3DMATRIX	base;					// 置く場所を、カメラから見たもの
	MATRIX			*matrices;				// ボーンごとの、行列のコマンド。huzx3dRender の間だけ使う

	// またがる三角形
	// 列は2つ置いて、交代で使う。片方を HuC6273 が読んでいる間に、もう片方を書き換える
	int				jointBank;
	int				jointAddress[2];
	int				jointNo;				// 描くほう
	int				isJointOld;				// 姿勢が変わったので、動かし直す
};

// ファイルの中の、ボーン1つ（16bit ずつ数えた場所）
#define	BONE_PARENT			(0)
#define	BONE_NAME			(1)
#define	BONE_ROTATE			(2)
#define	BONE_MOVE			(6)
#define	BONE_WORDS			(12)

// ボーン1つの、親から見た姿勢
typedef struct _POSE {
	short	q[4];							// x y z w。32767 が 1.0
	int		t[3];
} POSE;

// 全体で1つのもの
typedef struct _X3D {
	char			*heap;					// 空いているところ
	char			*heapTop;
	char			*heapEnd;
	MESH			*meshes;
	int				bankNext;				// まだ使っていないバンク
	int				pictureBank;			// 絵を詰めている途中のバンク。なければ -1
	int				pictureLine;
	int				commandBank;			// コマンドの列を詰めている途中のバンク。なければ -1
	int				commandAddress;
	int				mode;					// 明るさと色の分け方
	int				colorMax;				// 明るさが最大の色
	int				isDrawing;				// コマンドの列が動いている
	int				holes;					// 今の網目
	int				isTwoSided;				// 今、裏向きの面も描くか
	int				isFlipping;				// 画面の切り替えを頼んである
	volatile int	flipCount;				// 切り替わったのを確かめた回数
	int				isWorking;				// HuC6273 を待つ間に、またがる三角形の計算を進める
	int				runBank;				// 最後に動かしたコマンドの列の、バンク
	int				flipBank;				// 画面を切り替えるコマンドの列
	int				flipAddress;
	int				flipWords;
	HUZX3DMATRIX	view;
	int				lensX;					// 横の倍率（1.0 が 128）
	int				lensZ;					// 奥行きの倍率（1.0 が 256）
	int				nearZ;
	int				farZ;
	int				ambient;
	HUZX3DLIGHT		lights[2];
	HUZX3DMODEL		*orders[HUZX3D_ORDER_MAX];
	int				orderCount;
} X3D;
extern X3D gHuzx3d;

void *huzx3dAlloc(int size);
void huzx3dDefaults(void);
void huzx3dSend(const unsigned short *command, int words);
int huzx3dReadInt(const unsigned short *p);
void huzx3dReadBone(POSE *out, const unsigned short *bone);
void huzx3dSetLocal(HUZX3DMATRIX *out, const POSE *pose);
void huzx3dUpdatePose(HUZX3DMODEL *model);
int huzx3dAllocCommand(int words, int *bank, int *address);
int huzx3dLoadJoint(MESH *mesh, const unsigned short *p);
int huzx3dCreateJoint(HUZX3DMODEL *model);
void huzx3dStartJoint(void);
int huzx3dWorkJoint(void);
void huzx3dFinishJoint(HUZX3DMODEL *model);
const unsigned short *huzx3dGetMatrix(HUZX3DMODEL *model, int bone);

#endif	// __HUZX3D_X3D_H__
