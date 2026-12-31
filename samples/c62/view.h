//--------------------------------------------------------------------------------------------------
// File		: view.h
// Desc		: 画面のラッパー。HuC6273 で 3D を描いて、後ろに KING の BG で、空と山を出す
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62_VIEW_H__
#define	__C62_VIEW_H__

#include "math3d.h"
#include "model.h"

// 色の番号（HuC6273 の C）。明るさは16段階
#define	COLOR_BLACK			(1)			// 車体
#define	COLOR_IRON			(2)			// 足まわり
#define	COLOR_SILVER		(3)			// ロッド、車輪のふち
#define	COLOR_WHITE			(4)			// 歩み板のふち
#define	COLOR_BRASS			(5)			// 真ちゅう
#define	COLOR_GLASS			(6)			// 窓
#define	COLOR_LAMP			(7)			// 前照灯
#define	COLOR_COAL			(8)			// 石炭
#define	COLOR_BALLAST		(9)			// 砂利
#define	COLOR_SLEEPER		(10)		// 枕木
#define	COLOR_RED			(11)		// 尾灯、端の梁
#define	COLOR_SMOKE			(12)		// 煙。明るさは、光の計算ではなく、絵で決める
#define	COLOR_TEXT			(13)		// 字。0 が影、1 から TEXT_* の順
#define	COLOR_GREEN			(14)		// 木
#define	COLOR_CONCRETE		(15)		// ホーム
#define	COLOR_ROOF			(COLOR_GLASS)	// ホームの屋根。窓と同じ青
#define	COLOR_COUNT			(16)

// 色。HuC6273 は、9ビットの番号を、明るさ（I）4ビットと色（C）5ビットに分けて使う（番号 = I × 32 + C）
#define	PALETTE_3D(color, light)	((light) * 32 + (color))

#define	SCREEN_W			(256)
#define	SCREEN_H			(240)

// 画面での位置
typedef struct _POINT {
	int	x;
	int	y;
	int	z;				// 奥行き。HuC6273 のスプライトに使う値
	int	distance;		// METER が 1m
} POINT;

void viewInit(void);
void viewExit(void);

// カメラ。target のまわりを回る
void viewCamera(int targetX, int targetY, int yaw, int pitch, int distance);

// 視点の X と Z
int viewEyeX(void);
int viewEyeZ(void);

// 画面に入るか。X の方向に、前後へ half ずつ延びていて、太さが radius のものとして調べる
int viewIsVisible(int x, int y, int z, int half, int radius);

// 画面での位置を求める。近すぎるときは 0 を返す
int viewProject(POINT *out, int x, int y, int z);

// 描く。viewCamera のあとに、部品の数だけ呼ぶ
void viewDraw(const MODEL *model, const MATRIX *matrix);

// HuC6273 の印（AURORA_IRQ_*）が立つのを待って、消す
void viewWaitIrq(int mask);

// 描き終わるのを待って、スプライトを重ねて、画面に出す
void viewUpdate(void);

#endif	// __C62_VIEW_H__
