//--------------------------------------------------------------------------------------------------
// File		: math3d.h
// Desc		: 3D の計算。固定小数点
//			: 座標は、X が右（機関車の前）、Y が上、Z が手前（機関車の右）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62_MATH3D_H__
#define	__C62_MATH3D_H__

// 角度。1周が 256
#define	ANGLE_ONE			(256)

// 向きの値。1.0 が 4096
#define	ROT_BITS			(12)
#define	ROT_ONE				(1 << ROT_BITS)

// 長さ。1m が 256
#define	METER				(256)
#define	CM(value)			((value) * METER / 100)

// 向きと位置。点 p は、m × p + t に動く
typedef struct _MATRIX {
	int		m[3][3];		// ROT_ONE が 1.0
	int		t[3];			// METER が 1m
} MATRIX;

int mathSin(int angle);
int mathCos(int angle);
int mathSqrt(int value);
void matrixIdentity(MATRIX *out);
void matrixRotateX(MATRIX *out, int angle);
void matrixRotateY(MATRIX *out, int angle);
void matrixRotateZSinCos(MATRIX *out, int sin, int cos);
void matrixMultiply(MATRIX *out, const MATRIX *a, const MATRIX *b);

#endif	// __C62_MATH3D_H__
