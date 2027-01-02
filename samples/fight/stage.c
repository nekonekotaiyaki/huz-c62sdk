//--------------------------------------------------------------------------------------------------
// File		: stage.c
// Desc		: 舞台。KING の BG を2枚使う
//			: BG0 は空と山と地面。BG1 は、上のほうに木立、下のほうに手前の草が描いてある
//			: 木立は2頭の奥、草は2頭の手前。1枚の面の前後は1つしか決められないので、間の線で、優先順位を書き換える
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/king.h>
#include <huz/nt.h>
#include "file.h"
#include "plane.h"
#include "raster.h"
#include "stage.h"

// KRAM（ワード）
#define	KRAM_BAT			(0x0000)
#define	KRAM_CG				(0x0800)
#define	KRAM_FRONT_BAT		(0x8800)
#define	KRAM_FRONT_CG		(0x9000)

// 奥行き。カメラが1ドット動いたとき、何ドット動くか（/256）
#define	SPEED_SKY			(24)
#define	SPEED_TREE			(96)
#define	SPEED_FAR			(112)			// 地面の、一番奥の線
#define	SPEED_ONE			(256)			// 足元の線。2頭と同じ
#define	SPEED_GRASS			(400)

#define	LINE_GROUND			(166)			// 地面が始まる線
#define	LINE_SWITCH			(184)			// BG1 の、木立と草の間。何も描いていない
#define	LINE_BOTTOM			(240)
#define	GROUND_STEP			(2)				// 地面は、2線ごとにずらす

#define	PRIORITY_BACK		NT_PRIORITY_KING(2, 3, 0, 0)
#define	PRIORITY_FRONT		NT_PRIORITY_KING(2, 6, 0, 0)		// BG1 を、スプライト（5）より手前に

//--------------------------------------------------------------------------------------------------
// stageInit
// Desc		: 絵を送って、BG0 と BG1 を、512 × 256 の16色のタイルにする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void stageInit(void)
{
	static const unsigned short program[PLANE_PROGRAM] = {
		KING_BG_READ_BAT(0), KING_BG_READ_BAT(1), KING_BG_READ_BLOCK(0, 0), KING_BG_READ_BLOCK(0, 1),
		KING_BG_READ_BLOCK(1, 0), KING_BG_READ_BLOCK(1, 1), KING_BG_READ_NONE, KING_BG_READ_NONE,
		KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
		KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	};

	fileMapToKing(gStageMap, KRAM_BAT, 0);
	filePictureToKing(gStageKcg, KRAM_CG);
	fileMapToKing(gFrontMap, KRAM_FRONT_BAT, 0);
	filePictureToKing(gFrontKcg, KRAM_FRONT_CG);

	planeProgram(program);
	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_BLOCK_16COLOR) | KING_BG_PLANE(1, KING_BG_BLOCK_16COLOR));
	king_write_reg(KING_BG_WRAP, 3);							// 端の外は、同じ絵をくり返す
	king_write_reg(KING_BG_BAT0, PLANE_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_CG0, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_SUB_BAT0, PLANE_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_SUB_CG0, PLANE_UNIT(KRAM_CG));
	king_write_reg(KING_BG_BAT1, PLANE_UNIT(KRAM_FRONT_BAT));
	king_write_reg(KING_BG_CG1, PLANE_UNIT(KRAM_FRONT_CG));
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(9, 8) | KING_BG_SUB_SIZE(9, 8));
	king_write_reg(KING_BG_SIZE1, KING_BG_SIZE(9, 8));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ORDER(0, 1) | KING_BG_ORDER(1, 2));
}
//--------------------------------------------------------------------------------------------------
// stageDraw
// Desc		: 線ごとの書き換えの表を作る。地面は、手前の線ほど速くずらすと、奥へ延びて見える
// Param	: 画面の左端の、舞台での X
//			: 上へずらすドット数（0 以上）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void stageDraw(int camera, int shake)
{
	int line;
	int speed;

	rasterBegin();
	rasterLine(0);
	rasterSetNt(NT_PRIORITY1, PRIORITY_BACK);
	rasterSet(KING_BG_SCROLL_Y0, shake);
	rasterSet(KING_BG_SCROLL_Y1, shake);
	rasterSet(KING_BG_SCROLL_X0, camera * SPEED_SKY >> 8);
	rasterSet(KING_BG_SCROLL_X1, camera * SPEED_TREE >> 8);
	for (line = LINE_GROUND; line < LINE_BOTTOM; line += GROUND_STEP) {
		speed = SPEED_FAR + (SPEED_ONE - SPEED_FAR) * (line - LINE_GROUND) / (STAGE_GROUND - LINE_GROUND);
		rasterLine(line);
		rasterSet(KING_BG_SCROLL_X0, camera * speed >> 8);
		if (line == LINE_SWITCH) {
			rasterSetNt(NT_PRIORITY1, PRIORITY_FRONT);
			rasterSet(KING_BG_SCROLL_X1, camera * SPEED_GRASS >> 8);
		}
	}
	rasterEnd();
}
