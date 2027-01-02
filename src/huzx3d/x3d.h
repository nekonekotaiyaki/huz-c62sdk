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
};

// 部品。コマンドの列は、テクスチャのメモリに置いてある
typedef struct _PART {
	short	bone;
	short	material;
	int		bank;
	int		address;
	int		words;
} PART;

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
} MESH;

struct _HUZX3DMODEL {
	const MESH		*mesh;
	HUZX3DMATERIAL	**materials;
	HUZX3DMATRIX	world;
	HUZX3DMATRIX	*local;					// 親から見た姿勢
	HUZX3DMATRIX	*pose;					// モデルの中での姿勢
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
	int				isFlipping;				// 画面の切り替えを頼んである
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

#endif	// __HUZX3D_X3D_H__
