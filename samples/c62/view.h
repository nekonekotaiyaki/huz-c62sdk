//--------------------------------------------------------------------------------------------------
// File		: view.h
// Desc		: 画面のラッパー。HuC6273 で 3D を描いて、後ろに KING の BG で空を出す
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
#define	COLOR_COUNT			(12)

void viewInit(void);
void viewExit(void);

// カメラ。target のまわりを回る
void viewCamera(int targetX, int targetY, int yaw, int pitch, int distance);

// 視点の Z。正なら機関車の右側、負なら左側から見ている
int viewEyeZ(void);

// 描く。viewCamera のあとに、部品の数だけ呼ぶ
void viewDraw(const MODEL *model, const MATRIX *matrix);

// 描き終わるのを待って、画面に出す
void viewUpdate(void);

#endif	// __C62_VIEW_H__
