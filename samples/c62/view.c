//--------------------------------------------------------------------------------------------------
// File		: view.c
// Desc		: 画面のラッパー。HuC6273 で 3D を描いて、後ろに KING の BG で、空と山を出す
//			: 手前から、HuC6273、KING の BG0（空と山と地面）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/aurora.h>
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "sprite.h"
#include "view.h"

#define	WORDS(array)		(sizeof(array) / sizeof((array)[0]))

// 3D の色の番号（C）は 0〜15 だけを使って、残り（16〜31）の16色ずつを、KING の BG に使う
#define	PALETTE_BAND				(16)		// KING の、奇数番目のパレット
#define	LIGHT_COUNT			(16)

// 空と地面。1つの帯が16ドットで、色の境目は、市松模様で混ぜる
#define	BAND_COUNT			(17)
#define	BAND_SKY			(11)		// 空の帯の数
#define	BAND_ROWS			(2)			// 1つの帯の、タイルの段の数
#define	BAND_COLORS			(15)		// 1つのパレットに入る帯の数。端の1つは、次のパレットにも入れる
#define	MAP_W				(32)
#define	MAP_H				(64)		// 見下ろしたときのために、地面を下へ長く作る
#define	TILE_WORDS			(16)
#define	KRAM_BAT			(0x0000)
#define	KRAM_TILE			(0x0800)
#define	KRAM_UNIT(address)	((address) >> 10)
// 山。地平線の上の、タイル MOUNTAIN_ROWS 段分。横に1周つながる
#define	MOUNTAIN_ROWS		(3)
#define	MOUNTAIN_PALETTE	(5)			// KING のパレット
#define	MOUNTAIN_TILE		(64)		// タイルの番号の始まり
#define	MOUNTAIN_COLOR		(15)
#define	SCROLL_YAW			(6)			// 向き1で、横に動くドット数。1周が、絵の幅の倍数になる
#define	HORIZON				(BAND_SKY * BAND_ROWS * 8)	// 絵の中の、地平線の高さ

// 遠近。画面の横の端（128ドット）は、距離の半分の広さになる
//   行列の値は 1.0 が 128。4行目で距離を求めて、HuC6273 が割る
//   全体を PRECISION 倍しておくと、割ったときに元に戻って、その分だけ細かく計算できる
//   頂点の座標は 16m が 1.0 なので、位置も 16m で割る
#define	PRECISION			(4)
#define	NEAR				(5 * METER)		// これより近いものは描かない
#define	FAR					(400 * METER)
#define	UNIT_BITS			(12)			// 16m（1.0）が、位置の 4096

static const unsigned short sSetup[] = {
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_IC_MASK, 1), AURORA_PE_I4C5,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_MASK, 1), 0xFFFF,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_TARGET, 1), AURORA_PE_WRITE_COLOR | AURORA_PE_WRITE_Z,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CONTROL, 1), 0,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CLEAR_COLOR, 1), 0,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CLEAR_MASK, 1), 0xFFFF,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CLEAR_Z, 1), 0,			// 一番奥
	AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_CONTROL, 1),
		AURORA_TE_IC_MODE | AURORA_TE_LIGHT_ON | AURORA_TE_SPECULAR_ON | AURORA_TE_CULL_BACK | AURORA_TE_MESH_OFF,
	AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_CLIP, 4), 0, 0, SCREEN_W - 1, SCREEN_H - 1,
	AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_WINDOW, 4), SCREEN_W / 2, SCREEN_W / 2, -SCREEN_W / 2, SCREEN_H / 2,
	// 環境光、拡散（夕日、空）、反射（夕日、空）
	AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_LIGHT_RATE, 5), 0x1800, 0x5000, 0x2800, 0x4000, 0x1000,
};

// ここまでの 3D を描き終わったら知らせる（AURORA_IRQ_PE_SYNC）。スプライトは、3D とは別に動くので、これを待ってから描く
static const unsigned short sSync[] = {
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CONTROL, 1), AURORA_PE_SYNC,
};

// 画面を切り替えて、消し終わったら知らせる（AURORA_IRQ_PE_SYNC）
// 切り替えと消去が終わるまで待たされるのは、次に FRAME_CONTROL を書くとき。だから、何もしない FRAME_CONTROL を
// 1つ挟んでから、知らせを頼む。挟まないと、切り替わる前のバッファに、次の絵を描いてしまう <Appendix A>
static const unsigned short sSwap[] = {
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_FRAME_CONTROL, 1),
		AURORA_PE_SWAP | AURORA_PE_SHOW_OTHER | AURORA_PE_SWAP_VBLANK,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_FRAME_CONTROL, 1),
		0,				// 何もしない切り替え
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CONTROL, 1),
		AURORA_PE_SYNC,
};

// KING の BG が、8ドットを出す間に KRAM を読む順番
static const unsigned short sMicro[] = {
	KING_BG_READ_BAT(0), KING_BG_READ_NONE, KING_BG_READ_BLOCK(0, 0), KING_BG_READ_BLOCK(0, 1),
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
};

// 光の来る向き（ROT_ONE が 1.0）。夕日は右前の低いところ、空の明かりは上から
static const int sLight[2][3] = {
	{ 2400, 1800, 2790 },
	{ -1500, 3700, -900 },
};

// 色。暗いほうから16段階。物の色の、明るい6段階は、光っているところ
static const unsigned short sColors[COLOR_COUNT - 1][16] = {
	{
		NT_COLOR(6, 8, 8), NT_COLOR(13, 8, 8), NT_COLOR(19, 8, 8), NT_COLOR(26, 8, 8),
		NT_COLOR(32, 8, 8), NT_COLOR(39, 8, 8), NT_COLOR(45, 8, 8), NT_COLOR(52, 8, 8),
		NT_COLOR(58, 8, 8), NT_COLOR(65, 8, 8), NT_COLOR(92, 8, 8), NT_COLOR(119, 8, 8),
		NT_COLOR(146, 8, 8), NT_COLOR(173, 8, 8), NT_COLOR(200, 8, 8), NT_COLOR(227, 8, 8),
	},
	{
		NT_COLOR(5, 8, 8), NT_COLOR(13, 8, 8), NT_COLOR(20, 8, 8), NT_COLOR(27, 8, 8),
		NT_COLOR(34, 8, 8), NT_COLOR(41, 8, 8), NT_COLOR(48, 8, 8), NT_COLOR(55, 8, 8),
		NT_COLOR(62, 8, 8), NT_COLOR(70, 8, 8), NT_COLOR(88, 8, 8), NT_COLOR(107, 8, 8),
		NT_COLOR(126, 8, 8), NT_COLOR(145, 8, 8), NT_COLOR(163, 8, 8), NT_COLOR(182, 8, 8),
	},
	{
		NT_COLOR(25, 8, 8), NT_COLOR(41, 8, 8), NT_COLOR(56, 8, 8), NT_COLOR(72, 8, 8),
		NT_COLOR(88, 8, 8), NT_COLOR(104, 8, 8), NT_COLOR(120, 8, 8), NT_COLOR(136, 8, 8),
		NT_COLOR(152, 8, 8), NT_COLOR(168, 8, 8), NT_COLOR(182, 8, 8), NT_COLOR(197, 8, 8),
		NT_COLOR(211, 8, 8), NT_COLOR(226, 8, 8), NT_COLOR(240, 8, 8), NT_COLOR(255, 8, 8),
	},
	{
		NT_COLOR(50, 8, 8), NT_COLOR(68, 8, 8), NT_COLOR(86, 8, 8), NT_COLOR(104, 8, 8),
		NT_COLOR(122, 8, 8), NT_COLOR(140, 8, 8), NT_COLOR(158, 8, 8), NT_COLOR(176, 8, 8),
		NT_COLOR(194, 8, 8), NT_COLOR(212, 8, 8), NT_COLOR(219, 8, 8), NT_COLOR(226, 8, 8),
		NT_COLOR(233, 8, 8), NT_COLOR(241, 8, 8), NT_COLOR(248, 8, 8), NT_COLOR(255, 8, 8),
	},
	{
		NT_COLOR(26, 7, 9), NT_COLOR(40, 7, 9), NT_COLOR(54, 7, 9), NT_COLOR(68, 6, 9),
		NT_COLOR(82, 6, 9), NT_COLOR(97, 6, 10), NT_COLOR(111, 5, 10), NT_COLOR(125, 5, 10),
		NT_COLOR(139, 5, 10), NT_COLOR(154, 4, 10), NT_COLOR(167, 5, 10), NT_COLOR(181, 5, 10),
		NT_COLOR(195, 5, 10), NT_COLOR(209, 5, 9), NT_COLOR(223, 5, 9), NT_COLOR(237, 6, 9),
	},
	{
		NT_COLOR(11, 8, 8), NT_COLOR(17, 8, 8), NT_COLOR(24, 9, 8), NT_COLOR(31, 9, 8),
		NT_COLOR(38, 9, 8), NT_COLOR(45, 9, 8), NT_COLOR(52, 9, 7), NT_COLOR(58, 9, 7),
		NT_COLOR(65, 9, 7), NT_COLOR(72, 9, 7), NT_COLOR(95, 9, 7), NT_COLOR(117, 9, 7),
		NT_COLOR(140, 9, 7), NT_COLOR(162, 9, 7), NT_COLOR(185, 9, 7), NT_COLOR(207, 9, 7),
	},
	{
		NT_COLOR(76, 7, 9), NT_COLOR(93, 7, 9), NT_COLOR(110, 6, 9), NT_COLOR(128, 6, 9),
		NT_COLOR(145, 6, 9), NT_COLOR(162, 6, 9), NT_COLOR(179, 6, 9), NT_COLOR(196, 6, 9),
		NT_COLOR(213, 6, 9), NT_COLOR(231, 6, 9), NT_COLOR(234, 6, 9), NT_COLOR(238, 6, 9),
		NT_COLOR(242, 7, 9), NT_COLOR(246, 7, 8), NT_COLOR(250, 7, 8), NT_COLOR(253, 8, 8),
	},
	{
		NT_COLOR(4, 8, 8), NT_COLOR(7, 8, 8), NT_COLOR(11, 8, 8), NT_COLOR(14, 8, 8),
		NT_COLOR(17, 8, 8), NT_COLOR(21, 8, 8), NT_COLOR(24, 8, 8), NT_COLOR(27, 8, 8),
		NT_COLOR(30, 8, 8), NT_COLOR(34, 8, 8), NT_COLOR(48, 8, 8), NT_COLOR(63, 8, 8),
		NT_COLOR(77, 8, 8), NT_COLOR(92, 8, 8), NT_COLOR(107, 8, 8), NT_COLOR(121, 8, 8),
	},
	{
		NT_COLOR(22, 8, 8), NT_COLOR(33, 8, 8), NT_COLOR(43, 8, 8), NT_COLOR(54, 8, 8),
		NT_COLOR(64, 8, 8), NT_COLOR(74, 8, 9), NT_COLOR(85, 8, 9), NT_COLOR(95, 8, 9),
		NT_COLOR(106, 8, 9), NT_COLOR(116, 7, 9), NT_COLOR(128, 7, 9), NT_COLOR(140, 7, 9),
		NT_COLOR(152, 7, 9), NT_COLOR(164, 7, 9), NT_COLOR(176, 7, 9), NT_COLOR(189, 7, 9),
	},
	{
		NT_COLOR(12, 8, 8), NT_COLOR(18, 8, 8), NT_COLOR(23, 8, 8), NT_COLOR(29, 8, 8),
		NT_COLOR(35, 8, 8), NT_COLOR(41, 8, 9), NT_COLOR(47, 8, 9), NT_COLOR(53, 7, 9),
		NT_COLOR(59, 7, 9), NT_COLOR(64, 7, 9), NT_COLOR(73, 7, 9), NT_COLOR(82, 7, 9),
		NT_COLOR(91, 7, 9), NT_COLOR(99, 7, 9), NT_COLOR(108, 7, 9), NT_COLOR(117, 7, 9),
	},
	{
		NT_COLOR(12, 8, 9), NT_COLOR(20, 8, 9), NT_COLOR(27, 7, 10), NT_COLOR(35, 7, 10),
		NT_COLOR(42, 7, 11), NT_COLOR(50, 7, 11), NT_COLOR(58, 7, 11), NT_COLOR(65, 7, 12),
		NT_COLOR(73, 6, 12), NT_COLOR(80, 6, 13), NT_COLOR(97, 6, 12), NT_COLOR(113, 6, 12),
		NT_COLOR(130, 6, 12), NT_COLOR(146, 6, 12), NT_COLOR(163, 6, 12), NT_COLOR(179, 6, 11),
	},
	{
		NT_COLOR(36, 8, 8), NT_COLOR(49, 8, 8), NT_COLOR(63, 8, 8), NT_COLOR(76, 8, 8),
		NT_COLOR(90, 8, 9), NT_COLOR(103, 8, 9), NT_COLOR(117, 8, 9), NT_COLOR(130, 8, 9),
		NT_COLOR(144, 8, 9), NT_COLOR(157, 8, 9), NT_COLOR(171, 8, 9), NT_COLOR(184, 8, 9),
		NT_COLOR(198, 8, 8), NT_COLOR(211, 8, 8), NT_COLOR(225, 8, 8), NT_COLOR(238, 8, 8),
	},
	{
		NT_COLOR(16, 8, 8), NT_COLOR(250, 8, 8), NT_COLOR(225, 3, 10), NT_COLOR(120, 6, 13),
		NT_COLOR(0, 8, 8), NT_COLOR(0, 8, 8), NT_COLOR(0, 8, 8), NT_COLOR(0, 8, 8),
		NT_COLOR(0, 8, 8), NT_COLOR(0, 8, 8), NT_COLOR(0, 8, 8), NT_COLOR(0, 8, 8),
		NT_COLOR(0, 8, 8), NT_COLOR(0, 8, 8), NT_COLOR(0, 8, 8), NT_COLOR(0, 8, 8),
	},
	{
		NT_COLOR(10, 7, 7), NT_COLOR(16, 7, 7), NT_COLOR(22, 7, 7), NT_COLOR(28, 7, 7),
		NT_COLOR(34, 7, 7), NT_COLOR(40, 7, 7), NT_COLOR(46, 7, 7), NT_COLOR(52, 7, 7),
		NT_COLOR(58, 7, 7), NT_COLOR(64, 7, 7), NT_COLOR(70, 7, 7), NT_COLOR(79, 7, 7),
		NT_COLOR(88, 7, 7), NT_COLOR(97, 7, 7), NT_COLOR(106, 7, 7), NT_COLOR(115, 7, 7),
	},
	{
		NT_COLOR(30, 8, 8), NT_COLOR(41, 8, 8), NT_COLOR(52, 8, 8), NT_COLOR(63, 8, 8),
		NT_COLOR(74, 8, 8), NT_COLOR(85, 8, 8), NT_COLOR(96, 8, 9), NT_COLOR(107, 8, 9),
		NT_COLOR(118, 8, 9), NT_COLOR(129, 8, 9), NT_COLOR(140, 8, 9), NT_COLOR(151, 8, 9),
		NT_COLOR(162, 8, 9), NT_COLOR(173, 8, 8), NT_COLOR(184, 8, 8), NT_COLOR(195, 8, 8),
	},
};

// 空の帯。上から下へ。最後の6つは地面
static const unsigned short sBands[BAND_COUNT] = {
	NT_COLOR(28, 9, 8),
	NT_COLOR(39, 10, 8),
	NT_COLOR(53, 10, 8),
	NT_COLOR(73, 10, 8),
	NT_COLOR(95, 10, 8),
	NT_COLOR(117, 9, 9),
	NT_COLOR(140, 8, 10),
	NT_COLOR(163, 7, 10),
	NT_COLOR(186, 6, 10),
	NT_COLOR(208, 6, 10),
	NT_COLOR(226, 6, 9),
	NT_COLOR(84, 7, 8),
	NT_COLOR(76, 7, 8),
	NT_COLOR(67, 7, 8),
	NT_COLOR(58, 7, 8),
	NT_COLOR(50, 7, 8),
	NT_COLOR(43, 7, 8),
};
static const unsigned short sMountainColor = NT_COLOR(70, 9, 9);

static MATRIX sCamera;
static int sIsDrawing;		// 形のコマンドの列が、動いている

static void Swap(void);
static void InitAurora(void);
static void InitKing(void);
static void InitNt(void);
static void LoadBands(void);
static void LoadMountain(void);
static void WaitDraw(void);

//--------------------------------------------------------------------------------------------------
// viewWaitIrq
// Desc		: HuC6273 の印が立つのを待って、消す
// Param	: AURORA_IRQ_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
void viewWaitIrq(int mask)
{
	while ((aurora_read_reg(AURORA_IRQ_STATUS) & mask) == 0) {
		;
	}
	aurora_write_reg(AURORA_IRQ_CLEAR, mask);
}
//--------------------------------------------------------------------------------------------------
// Swap
// Desc		: 描き終わるのと帰線期間を待って、描いたバッファを見せる。もう1枚は消えて、次に描けるようになる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Swap(void)
{
	aurora_send_command(sSwap, WORDS(sSwap));
	viewWaitIrq(AURORA_IRQ_PE_SYNC);
}
//--------------------------------------------------------------------------------------------------
// InitAurora
// Desc		: HuC6273 を決める。HuC6261 につないで、下位の HuC6270 と入れ替える
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitAurora(void)
{
	aurora_write_reg(AURORA_RESET, AURORA_HARD_RESET);
	aurora_write_reg(AURORA_IRQ_MASK, 0);
	aurora_write_reg(AURORA_IRQ_CLEAR, 0xFFFF);
	aurora_write_reg(AURORA_MISC_STATUS, AURORA_SELECT | AURORA_NO_END_WORD);
	// バッファを埋める代わりに、描いていない所を透明とみなす。埋める時間（1フレームの3分の1くらい）が要らない
	// 256x240 で、AURORA_PE_SHOW_OTHER と AURORA_PE_SWAP_VBLANK で切り替えるときだけ使える
	aurora_write_reg(AURORA_DISPLAY_CONTROL, AURORA_CLEAR_NONE | AURORA_CLEAR_HIDDEN);
	aurora_write_reg(AURORA_H_TIMING, AURORA_H_TIMING_256);
	aurora_write_reg(AURORA_V_TIMING, AURORA_V_TIMING_240);
	aurora_send_command(sSetup, WORDS(sSetup));

	// 2枚のバッファを、両方とも消しておく
	Swap();
	Swap();
}
//--------------------------------------------------------------------------------------------------
// LoadBands
// Desc		: 空と地面の帯を、KING のタイルにする
//			: タイルは、色ごとに2つ。1つは塗りつぶし、もう1つは次の色との市松模様
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadBands(void)
{
	unsigned short tile[TILE_WORDS];
	unsigned short line[MAP_W];
	int color;
	int band;
	int no;
	int x;
	int y;

	for (color = 1; color <= BAND_COLORS; color++) {
		for (y = 0; y < TILE_WORDS; y++) {
			tile[y] = color * 0x1111;
		}
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_TILE + (color * 2) * TILE_WORDS, 1), tile, TILE_WORDS);
		for (y = 0; y < TILE_WORDS; y++) {
			tile[y] = color * 0x1111 + (((y & 2) != 0) ? 0x0101 : 0x1010);
		}
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_TILE + (color * 2 + 1) * TILE_WORDS, 1), tile, TILE_WORDS);
	}

	for (y = 0; y < MAP_H; y++) {
		band = y / BAND_ROWS;
		if (band >= BAND_COUNT - 1) {
			band = BAND_COUNT - 1;
		}
		// 帯の2段目は、次の帯と混ぜる。空と地面の境目と、最後の帯は混ぜない
		no = (band % (BAND_COLORS - 1) + 1) * 2;
		if (((y % BAND_ROWS) != 0) && (band != BAND_SKY - 1) && (band != BAND_COUNT - 1)) {
			no++;
		}
		for (x = 0; x < MAP_W; x++) {
			line[x] = KING_BG_TILE(PALETTE_BAND / 16 + (band / (BAND_COLORS - 1)) * 2, no);
		}
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_BAT + y * MAP_W, 1), line, MAP_W);
	}
}
//--------------------------------------------------------------------------------------------------
// LoadMountain
// Desc		: 山を、KING のタイルにして、地平線の上に並べる
//			: 山の高さは、周期の違う波を足して作る。後ろの空は、帯と同じ模様にする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadMountain(void)
{
	unsigned short tile[TILE_WORDS];
	unsigned short line[MAP_W];
	int top;
	int band;
	int color;
	int row;
	int column;
	int x;
	int y;
	int i;

	for (row = 0; row < MOUNTAIN_ROWS; row++) {
		top = BAND_SKY * BAND_ROWS - MOUNTAIN_ROWS + row;		// タイルの段
		band = top / BAND_ROWS;
		for (column = 0; column < MAP_W; column++) {
			for (y = 0; y < 8; y++) {
				tile[y * 2] = 0;
				tile[y * 2 + 1] = 0;
				for (x = 0; x < 8; x++) {
					i = column * 8 + x;
					i = ((mathSin(i * 2) * 3 + mathSin(i * 5 + 40) * 4 + mathSin(i * 11) * 2) >> ROT_BITS) + 11;	// 高さ
					color = band % (BAND_COLORS - 1) + 1;
					if (((top % BAND_ROWS) != 0) && (band != BAND_SKY - 1) && (((x + y) & 1) != 0)) {
						color++;
					}
					if ((MOUNTAIN_ROWS - row) * 8 - y <= i) {
						color = MOUNTAIN_COLOR;
					}
					tile[y * 2 + x / 4] |= color << ((3 - (x & 3)) * 4);
				}
			}
			king_write_kram(KING_KRAM_ADDRESS(0, KRAM_TILE + (MOUNTAIN_TILE + row * MAP_W + column) * TILE_WORDS, 1), tile, TILE_WORDS);
			line[column] = KING_BG_TILE(MOUNTAIN_PALETTE, MOUNTAIN_TILE + row * MAP_W + column);
		}
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_BAT + top * MAP_W, 1), line, MAP_W);
	}
}
//--------------------------------------------------------------------------------------------------
// InitKing
// Desc		: KING の BG を決める。BG0 だけを使う
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitKing(void)
{
	int i;

	king_write_reg(KING_KRAM_MODE, 1);
	king_write_reg(KING_KRAM_PAGE, 0);
	king_write_reg(KING_KR_CONTROL, 0);
	king_write_reg(KING_KS_CONTROL, 0);

	king_write_reg(KING_BG_PROGRAM_CONTROL, 0);
	king_write_reg(KING_BG_PROGRAM_ADDRESS, 0);
	for (i = 0; i < WORDS(sMicro); i++) {
		king_write_reg(KING_BG_PROGRAM_DATA, sMicro[i]);
	}
	king_write_reg(KING_BG_PROGRAM_CONTROL, KING_BG_PROGRAM_RUN);

	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_BLOCK_16COLOR));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ORDER(0, 1));
	king_write_reg(KING_BG_WRAP, 0x0001);		// BG0 は、端でつながる
	king_write_reg(KING_BG_BAT0, KRAM_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_SUB_BAT0, KRAM_UNIT(KRAM_BAT));
	king_write_reg(KING_BG_CG0, KRAM_UNIT(KRAM_TILE));
	king_write_reg(KING_BG_SUB_CG0, KRAM_UNIT(KRAM_TILE));
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(8, 9) | KING_BG_SUB_SIZE(8, 9));
	king_write_reg(KING_BG_SCROLL_X0, 0);
	king_write_reg(KING_BG_SCROLL_Y0, 0);
	LoadBands();
	LoadMountain();
}
//--------------------------------------------------------------------------------------------------
// InitNt
// Desc		: HuC6261 を決める。パレットと、面の重なり。表示はまだしない
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitNt(void)
{
	int color;
	int band;
	int i;

	for (color = 1; color < COLOR_COUNT; color++) {
		for (i = 0; i < LIGHT_COUNT; i++) {
			nt_write_palette(PALETTE_3D(color, i), &sColors[color - 1][i], 1);
		}
	}
	for (band = 0; band < BAND_COUNT; band++) {
		i = band / (BAND_COLORS - 1);
		nt_write_palette(PALETTE_BAND + i * 32 + band % (BAND_COLORS - 1) + 1, &sBands[band], 1);
		if ((i > 0) && (band % (BAND_COLORS - 1) == 0)) {
			nt_write_palette(PALETTE_BAND + (i - 1) * 32 + BAND_COLORS, &sBands[band], 1);		// 前のパレットの、端の色
		}
	}

	for (i = 1; i < MOUNTAIN_COLOR; i++) {
		nt_write_palette(MOUNTAIN_PALETTE * 16 + i, &sBands[i - 1], 1);
	}
	nt_write_palette(MOUNTAIN_PALETTE * 16 + MOUNTAIN_COLOR, &sMountainColor, 1);

	nt_write_reg(NT_PALETTE_BASE0, NT_PALETTE_BASE(0, 256));	// HuC6273 のときは、いつもこの値
	nt_write_reg(NT_PALETTE_BASE1, NT_PALETTE_BASE(0, 0));
	nt_write_reg(NT_PRIORITY0, NT_PRIORITY_SUP(6, 7, 0));		// HuC6273 の重なり。2つを続いた数にする
	nt_write_reg(NT_PRIORITY1, NT_PRIORITY_KING(4, 3, 2, 1));
	nt_write_reg(NT_BLEND, 0);
}
//--------------------------------------------------------------------------------------------------
// viewInit
// Desc		: 画面を使えるようにする。テクスチャのメモリも消えるので、形は、このあとで作ること
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void viewInit(void)
{
	nt_write_reg(NT_CONTROL, 0);			// 準備ができるまで、何も出さない
	sup_write_reg(0, SUP_CONTROL, 0);		// HuC6270 は使わない
	sup_write_reg(1, SUP_CONTROL, 0);
	InitAurora();
	InitKing();
	InitNt();
	matrixIdentity(&sCamera);
	sIsDrawing = 0;
	spriteInit();

	// HuC6273 を出すときも、HuC6270 の BG とスプライトの、両方を表示にする
	nt_write_reg(NT_CONTROL, NT_LINE_263 | NT_DOT_5MHZ | NT_SHOW_BG | NT_SHOW_SPRITE | NT_SHOW_KING0);
}
//--------------------------------------------------------------------------------------------------
// viewExit
// Desc		: 何も出さない状態に戻す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void viewExit(void)
{
	nt_write_reg(NT_CONTROL, 0);
	aurora_write_reg(AURORA_RESET, AURORA_HARD_RESET);		// HuC6261 には、HuC6270 がつながる
	king_write_reg(KING_BG_MODE, 0);
	king_write_reg(KING_BG_PRIORITY, 0);
}
//--------------------------------------------------------------------------------------------------
// viewCamera
// Desc		: カメラを決める。光の向きと、空の高さも合わせる
// Param	: 見るところの X
//			: Y
//			: 左右の向き（0 で、機関車の右側から見る）
//			: 見下ろす角度
//			: 見るところまでの距離
// Return	: なし
//--------------------------------------------------------------------------------------------------
void viewCamera(int targetX, int targetY, int yaw, int pitch, int distance)
{
	unsigned short command[4 * 2];
	unsigned short *p;
	MATRIX a;
	MATRIX b;
	MATRIX move;
	int value;
	int i;
	int j;

	// 見るところを原点に持ってきて、回して、奥へ離す
	matrixIdentity(&move);
	move.t[0] = -targetX;
	move.t[1] = -targetY;
	matrixRotateY(&a, yaw);
	matrixMultiply(&b, &a, &move);
	matrixRotateX(&a, pitch);
	a.t[2] = -distance;
	matrixMultiply(&sCamera, &a, &b);

	// 光の向きは、カメラから見た向きにする
	p = command;
	for (i = 0; i < 2; i++) {
		*p++ = AURORA_COMMAND(AURORA_CMD_WRITE_TE | ((i == 0) ? AURORA_TE_LIGHT1 : AURORA_TE_LIGHT2), 3);
		for (j = 0; j < 3; j++) {
			value = (sCamera.m[j][0] * sLight[i][0] + sCamera.m[j][1] * sLight[i][1] + sCamera.m[j][2] * sLight[i][2]) >> ROT_BITS;
			*p++ = value * 0x7FFF / (ROT_ONE + 8);		// 誤差で 1.0 を超えないように、少し小さくする
		}
	}
	WaitDraw();
	aurora_send_command(command, p - command);

	// 遠くの地平線は、見下ろすほど上に見える。横の端が距離の半分なので、ドット数は 256 × tan
	value = SCREEN_H / 2 - SCREEN_W * mathSin(pitch) / mathCos(pitch);
	value = HORIZON - value;
	if (value > MAP_H * 8 - SCREEN_H) {
		value = MAP_H * 8 - SCREEN_H;
	}
	king_write_reg(KING_BG_SCROLL_Y0, value);
	king_write_reg(KING_BG_SCROLL_X0, yaw * SCROLL_YAW);
}
//--------------------------------------------------------------------------------------------------
// viewEyeX
// Desc		: 視点の X を求める。カメラの行列を、逆にたどる
// Param	: なし
// Return	: X（METER が 1m）
//--------------------------------------------------------------------------------------------------
int viewEyeX(void)
{
	return (-(sCamera.m[0][0] * sCamera.t[0] + sCamera.m[1][0] * sCamera.t[1] + sCamera.m[2][0] * sCamera.t[2]) >> ROT_BITS);
}
//--------------------------------------------------------------------------------------------------
// viewEyeZ
// Desc		: 視点の Z を求める。カメラの行列を、逆にたどる
// Param	: なし
// Return	: Z（METER が 1m）
//--------------------------------------------------------------------------------------------------
int viewEyeZ(void)
{
	return (-(sCamera.m[0][2] * sCamera.t[0] + sCamera.m[1][2] * sCamera.t[1] + sCamera.m[2][2] * sCamera.t[2]) >> ROT_BITS);
}
//--------------------------------------------------------------------------------------------------
// viewIsVisible
// Desc		: 画面に入るかを調べる。入らないものは、描かずに飛ばす
// Param	: 中心の X
//			: Y
//			: Z
//			: X の方向に延びている長さの、半分
//			: 太さ（半径）
// Return	: 1 なら入る
//--------------------------------------------------------------------------------------------------
int viewIsVisible(int x, int y, int z, int half, int radius)
{
	int distance;
	int side;
	int height;
	int size;

	// NEAR をまたぐものは、HuC6273 が切ってくれる。視点の後ろまで届くものは描けない
	distance = -(((sCamera.m[2][0] * x + sCamera.m[2][1] * y + sCamera.m[2][2] * z) >> ROT_BITS) + sCamera.t[2]);
	size = radius + ((half * ((sCamera.m[2][0] < 0) ? -sCamera.m[2][0] : sCamera.m[2][0])) >> ROT_BITS);
	if ((distance - size < METER) || (distance + size > FAR)) {
		return (0);
	}
	// 画面の端は、距離の半分のところ。斜めなので、少し大きくみる。奥の端まで届くものも入れる
	side = ((sCamera.m[0][0] * x + sCamera.m[0][1] * y + sCamera.m[0][2] * z) >> ROT_BITS) + sCamera.t[0];
	height = ((sCamera.m[1][0] * x + sCamera.m[1][1] * y + sCamera.m[1][2] * z) >> ROT_BITS) + sCamera.t[1];
	distance = (distance + size) / 2 + radius + radius / 4;
	size = (half * ((sCamera.m[0][0] < 0) ? -sCamera.m[0][0] : sCamera.m[0][0])) >> ROT_BITS;
	return ((side - size < distance) && (side + size > -distance) && (height < distance) && (height > -distance));
}
//--------------------------------------------------------------------------------------------------
// viewProject
// Desc		: 点の、画面での位置を求める。HuC6273 が 3D でする計算と同じ
// Param	: 出力先
//			: X
//			: Y
//			: Z
// Return	: 1 なら求まった。0 は、近すぎるか、後ろ
//--------------------------------------------------------------------------------------------------
int viewProject(POINT *out, int x, int y, int z)
{
	int distance;

	distance = -(((sCamera.m[2][0] * x + sCamera.m[2][1] * y + sCamera.m[2][2] * z) >> ROT_BITS) + sCamera.t[2]);
	if ((distance <= NEAR) || (distance >= FAR)) {
		return (0);
	}
	out->x = SCREEN_W / 2 + (((sCamera.m[0][0] * x + sCamera.m[0][1] * y + sCamera.m[0][2] * z) >> ROT_BITS) + sCamera.t[0]) * SCREEN_W / distance;
	out->y = SCREEN_H / 2 - (((sCamera.m[1][0] * x + sCamera.m[1][1] * y + sCamera.m[1][2] * z) >> ROT_BITS) + sCamera.t[1]) * SCREEN_W / distance;
	// 奥行きは、NEAR で 65535、FAR で 0
	out->z = 0xFFFF * (NEAR / METER) / ((FAR - NEAR) / METER) * ((FAR - distance) / 16) / (distance / 16);
	if (out->z > 0xFFFF) {
		out->z = 0xFFFF;
	}
	out->distance = distance;
	return (1);
}
//--------------------------------------------------------------------------------------------------
// WaitDraw
// Desc		: 動いているコマンドの列が終わるのを待つ。終わるまで、次のコマンドは送れない
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void WaitDraw(void)
{
	if (sIsDrawing) {
		viewWaitIrq(AURORA_IRQ_MACRO_DONE);
		sIsDrawing = 0;
	}
}
//--------------------------------------------------------------------------------------------------
// viewDraw
// Desc		: 形を1つ描く
// Param	: 形
//			: 動かし方
// Return	: なし
// CAUTION	: NEAR より手前に出た面は、HuC6273 が切ってくれる。ずっと後ろまで伸びるものは、消えることがある
//--------------------------------------------------------------------------------------------------
void viewDraw(const MODEL *model, const MATRIX *matrix)
{
	unsigned short command[17 + 10];
	unsigned short *p;
	MATRIX m;
	const int *r;
	int t;
	int i;
	int j;

	matrixMultiply(&m, &sCamera, matrix);

	p = command;
	*p++ = AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_OBJECT_MATRIX, 16);
	// X と Y。2倍すると、距離の半分が画面の端（1.0）になる
	//   向き: 4096 → 128 × PRECISION × 2 なので、÷4。位置: 4096（16m）→ 同じく ÷4
	for (i = 0; i < 2; i++) {
		r = m.m[i];
		for (j = 0; j < 3; j++) {
			*p++ = r[j] >> 2;
		}
		*p++ = m.t[i] >> 2;
	}
	// 奥行き。NEAR で 0、FAR で -1 になる。(Z + NEAR) × FAR ÷ (FAR - NEAR)
	r = m.m[2];
	for (j = 0; j < 3; j++) {
		*p++ = (r[j] * (FAR / METER) / ((FAR - NEAR) / METER)) >> 3;
	}
	t = m.t[2] + NEAR;
	*p++ = (t * (FAR / METER) / ((FAR - NEAR) / METER)) >> 3;
	// 距離。-Z
	for (j = 0; j < 3; j++) {
		*p++ = -r[j] >> 3;
	}
	*p++ = -m.t[2] >> 3;

	*p++ = AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_NORMAL_MATRIX, 9);
	for (i = 0; i < 3; i++) {
		for (j = 0; j < 3; j++) {
			t = m.m[i][j] * 8;
			if (t > 0x7FFF) {
				t = 0x7FFF;
			}
			*p++ = t;
		}
	}

	// 前の形を待つのは、ここまで計算してから。HuC6273 が前の形を描いている間に、CPU が次の計算をする
	WaitDraw();
	aurora_send_command(command, p - command);
	aurora_run_command(model->bank, model->address, model->words);
	sIsDrawing = 1;
}
//--------------------------------------------------------------------------------------------------
// viewUpdate
// Desc		: 3D を描き終わるのを待って、スプライトを重ねて、画面に出す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void viewUpdate(void)
{
	WaitDraw();
	aurora_send_command(sSync, WORDS(sSync));
	viewWaitIrq(AURORA_IRQ_PE_SYNC);
	spriteDraw();
	Swap();
}
