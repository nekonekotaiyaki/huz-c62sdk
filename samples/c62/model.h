//--------------------------------------------------------------------------------------------------
// File		: model.h
// Desc		: 形を組み立てる。円柱や箱を並べて、HuC6273 のコマンドの列（マクロ）にして、テクスチャのメモリに置く
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62_MODEL_H__
#define	__C62_MODEL_H__

// 向き。円柱の軸、円や箱の面の方向。(軸, u, v) は、X なら (x, y, z)、Y なら (y, z, x)、Z なら (z, x, y)
#define	AXIS_X				(0)
#define	AXIS_Y				(1)
#define	AXIS_Z				(2)

// 箱の、作る面
#define	FACE_X0				(0x01)
#define	FACE_X1				(0x02)
#define	FACE_Y0				(0x04)
#define	FACE_Y1				(0x08)
#define	FACE_Z0				(0x10)
#define	FACE_Z1				(0x20)
#define	FACE_ALL			(0x3F)

// テクスチャのメモリに置いた形
typedef struct _MODEL {
	int	bank;
	int	address;
	int	words;
} MODEL;

// 長さは、どれも math3d.h の METER が 1m。角度は 1周が ANGLE_ONE
void modelInit(void);
void modelBegin(void);
void modelEnd(MODEL *model);
void modelColor(int color);
void modelBox(int x0, int x1, int y0, int y1, int z0, int z1, int faces);
void modelTube(int axis, int a0, int a1, int u, int v, int r0, int r1, int start, int end, int sides);
void modelDisc(int axis, int a, int u, int v, int r, int start, int end, int sides, int isBack);
void modelRing(int axis, int a, int u, int v, int rIn, int rOut, int sides, int isBack);

#endif	// __C62_MODEL_H__
