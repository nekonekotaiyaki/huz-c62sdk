//--------------------------------------------------------------------------------------------------
// File		: draw_aurora.c
// Desc		: HuC6273 のスプライトで描く
//			: 手前から、HuC6273（猫、魚、字）、KING の BG1（雲）、BG0（景色）
//			: KING の BG は、どちらも内部ドット（1枚の絵）の256色
//			: 3D の機能は使わない。HuC6273 は、2枚のバッファの片方に描いて、描き終わったら切り替える
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/aurora.h>
#include <huz/king.h>
#include <huz/nt.h>
#include <huz/sup.h>
#include "art.h"
#include "draw.h"

// HuC6261 のパレットの分け方。HuC6273 は、512色全部を、9ビットの番号で直に使う
#define	PALETTE_TEXT		(0)			// 字
#define	PALETTE_KING		(128)		// 景色と雲
#define	PALETTE_SPRITE		(256)
#define	PALETTE_CLOUD		(7)			// 雲の色を置くところ。空の最後の段と一緒に使う（色が重ならない）
#define	CLOUD_COLOR			(14)		// 雲の色の番号（14 と 15）

// テクスチャのメモリ。バンク0 に絵、バンク1 にスプライトの表
#define	BANK_ART			(0)
#define	BANK_TABLE			(1)
#define	ART_CAT_Y			(0)			// 猫。32x32 を横に3つ
#define	ART_FISH_Y			(32)		// 魚、金の魚、ハート。16x16 を横に3つ
#define	ART_FISH_X			(0)
#define	ART_GOLD_X			(16)
#define	ART_HEART_X			(32)
#define	ART_FONT_Y			(64)		// 字。8x8 を横に 32
#define	FONT_COLUMNS		(32)
#define	TEXEL(x, y)			(((y) * 256 + (x)) * 2)		// unpacked のアドレス

// KRAM（ワード）
#define	KRAM_SCENE			(0x0000)	// BG0 の絵。256 × 256
#define	KRAM_CLOUD			(0x8000)	// BG1 の絵
#define	KRAM_UNIT(address)	((address) >> 10)	// CG のレジスタは、1024 ワード単位
#define	LINE_WORDS			(DRAW_W / 2)		// 256色は、1ワードに2ドット

#define	SPRITE_MAX			(128)		// 字も入れた、1フレームの数
#define	SCALE_ONE			(256)		// 等倍
#define	ANGLE_ONE			(64)		// 1周
#define	TILE_DOTS			(8)
#define	CLOUD_SPEED			(3)			// 雲が1ドット動くまでのフレーム数、2の何乗か
#define	FISH_SPIN			(1)			// 落ちる魚が、1フレームで回る角度
#define	CATCH_SPIN			(5)			// 取った魚が、1フレームで回る角度
#define	CATCH_RISE			(2)			// 取った魚が、1フレームで上がるドット数
#define	CATCH_GROW			(20)		// 取った魚が、1フレームで大きくなる量
#define	HAPPY_SPEED			(4)			// 喜ぶ猫が、1フレームで揺れる角度
#define	HAPPY_SHIFT			(7)			// 揺れの小ささ。2の何乗分の1か

#define	COLOR_TEXT			(NT_COLOR(250, 8, 8))
#define	COLOR_SHADOW		(NT_COLOR(20, 9, 8))

#define	WORDS(array)		(sizeof(array) / sizeof((array)[0]))

// これから描くスプライトの表。先に描いたものほど手前にするので、後ろから詰める
static unsigned short sTable[SPRITE_MAX][AURORA_SCT_WORDS];
static int sTableTop;							// 使っている、一番前の番号
static char sText[DRAW_TEXT_H][DRAW_TEXT_W];	// 字の画面。空白は 0
static int sFrame;

// sin の、4分の1周分（256 で1）
static const short sSin[ANGLE_ONE / 4 + 1] = {
	0, 25, 50, 74, 98, 121, 142, 162, 181, 198, 213, 226, 237, 245, 251, 255, 256,
};

// KING の BG が、8ドットを出す間に KRAM を読む順番
static const unsigned short sMicro[] = {
	// バンク0。BG0 と BG1 の絵を、4ワードずつ
	KING_BG_READ_DOT(0, 0), KING_BG_READ_DOT(0, 1), KING_BG_READ_DOT(0, 2), KING_BG_READ_DOT(0, 3),
	KING_BG_READ_DOT(1, 0), KING_BG_READ_DOT(1, 1), KING_BG_READ_DOT(1, 2), KING_BG_READ_DOT(1, 3),
	// バンク1 は使わない
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
	KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE, KING_BG_READ_NONE,
};

// HuC6273 を決めるコマンド。色は、テクセルの値を、そのままパレットの番号にする
#define	PE_CONTROL			(AURORA_PE_COLOR_12BIT)
static const unsigned short sSetup[] = {
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CONTROL, 1), PE_CONTROL,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_IC_MASK, 1), AURORA_PE_IC_12BIT,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CLEAR_COLOR, 1), 0,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CLEAR_MASK, 1), 0xFFFF,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CLEAR_Z, 1), 0,
};

// 画面を切り替えて、消し終わったら知らせる（AURORA_IRQ_PE_SYNC）
// 切り替えと消去が終わるまで待たされるのは、次に FRAME_CONTROL を書くとき。だから、何もしない FRAME_CONTROL を
// 1つ挟んでから、知らせを頼む。挟まないと、切り替わる前のバッファに、次の絵を描いてしまう<Appendix A>
static const unsigned short sSwap[] = {
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_FRAME_CONTROL, 1),
		AURORA_PE_SWAP | AURORA_PE_SHOW_OTHER | AURORA_PE_SWAP_VBLANK,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_FRAME_CONTROL, 1),
		0,				// 何もしない切り替え
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CONTROL, 1),
		PE_CONTROL | AURORA_PE_SYNC,
};

static int Sin(int angle);
static void WaitIrq(int mask);
static void Swap(void);
static void InitAurora(void);
static void InitKing(void);
static void InitNt(void);
static void LoadSprite(int left, int top, const char *dots, int width, int palette);
static void LoadFont(void);
static const char *FindTile(char name);
static void LoadPicture(void);
static unsigned short *NewSprite(void);
static void AddSprite(int x, int y, int size, int source, int flip);
static void AddRotate(int x, int y, int size, int source, int flip, int angle, int scale);
static void AddText(void);

//--------------------------------------------------------------------------------------------------
// Sin
// Desc		: sin を求める
// Param	: 角度（1周が ANGLE_ONE）
// Return	: -256〜256
//--------------------------------------------------------------------------------------------------
static int Sin(int angle)
{
	int quarter;
	int value;

	quarter = angle & (ANGLE_ONE / 2 - 1);
	if (quarter > ANGLE_ONE / 4) {
		quarter = ANGLE_ONE / 2 - quarter;
	}
	value = sSin[quarter];
	return (((angle & (ANGLE_ONE / 2)) != 0) ? -value : value);
}
//--------------------------------------------------------------------------------------------------
// WaitIrq
// Desc		: HuC6273 の印が立つのを待って、消す。割り込みは使わずに、レジスタを見る
// Param	: AURORA_IRQ_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void WaitIrq(int mask)
{
	while ((aurora_read_reg(AURORA_IRQ_STATUS) & mask) == 0) {
		;
	}
	aurora_write_reg(AURORA_IRQ_CLEAR, mask);
}
//--------------------------------------------------------------------------------------------------
// Swap
// Desc		: 帰線期間を待って、描いたバッファを見せる。もう1枚は消えて、次に描けるようになる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Swap(void)
{
	aurora_send_command(sSwap, WORDS(sSwap));
	WaitIrq(AURORA_IRQ_PE_SYNC);
}
//--------------------------------------------------------------------------------------------------
// InitAurora
// Desc		: HuC6273 を決める。HuC6261 につないで、下位の HuC6270 と入れ替える
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitAurora(void)
{
	int i;

	aurora_write_reg(AURORA_RESET, AURORA_HARD_RESET);
	aurora_write_reg(AURORA_IRQ_MASK, 0);
	aurora_write_reg(AURORA_IRQ_CLEAR, 0xFFFF);
	aurora_write_reg(AURORA_MISC_STATUS, AURORA_SELECT | AURORA_NO_END_WORD);
	aurora_write_reg(AURORA_DISPLAY_CONTROL, AURORA_CLEAR_COLOR);
	aurora_write_reg(AURORA_H_TIMING, AURORA_H_TIMING_256);
	aurora_write_reg(AURORA_V_TIMING, AURORA_V_TIMING_240);
	aurora_write_reg(AURORA_SPRITE_CLIP_LEFT, 0);
	aurora_write_reg(AURORA_SPRITE_CLIP_TOP, 0);
	aurora_write_reg(AURORA_SPRITE_CLIP_RIGHT, DRAW_W - 1);
	aurora_write_reg(AURORA_SPRITE_CLIP_BOTTOM, DRAW_H - 1);
	aurora_send_command(sSetup, WORDS(sSetup));

	for (i = 0; i < ART_CAT_COUNT; i++) {
		LoadSprite(i * ART_CAT_SIZE, ART_CAT_Y, gArtCat[i], ART_CAT_SIZE, ART_PALETTE_CAT);
	}
	LoadSprite(ART_FISH_X, ART_FISH_Y, gArtFish, ART_ITEM_SIZE, ART_PALETTE_FISH);
	LoadSprite(ART_GOLD_X, ART_FISH_Y, gArtFish, ART_ITEM_SIZE, ART_PALETTE_GOLD);
	LoadSprite(ART_HEART_X, ART_FISH_Y, gArtHeart, ART_ITEM_SIZE, ART_PALETTE_HEART);
	LoadFont();

	// 2枚のバッファを、両方とも消しておく
	Swap();
	Swap();
}
//--------------------------------------------------------------------------------------------------
// InitKing
// Desc		: KING の BG を決める。BG0 が景色、BG1 が雲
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

	king_write_reg(KING_BG_MODE, KING_BG_PLANE(0, KING_BG_DOT_256COLOR) | KING_BG_PLANE(1, KING_BG_DOT_256COLOR));
	king_write_reg(KING_BG_PRIORITY, KING_BG_ORDER(0, 1) | KING_BG_ORDER(1, 2));
	king_write_reg(KING_BG_WRAP, 0x0003);
	king_write_reg(KING_BG_CG0, KRAM_UNIT(KRAM_SCENE));
	king_write_reg(KING_BG_SUB_CG0, KRAM_UNIT(KRAM_SCENE));
	king_write_reg(KING_BG_CG1, KRAM_UNIT(KRAM_CLOUD));
	king_write_reg(KING_BG_SIZE0, KING_BG_SIZE(8, 8) | KING_BG_SUB_SIZE(8, 8));
	king_write_reg(KING_BG_SIZE1, KING_BG_SIZE(8, 8));
	king_write_reg(KING_BG_SCROLL_X0, 0);
	king_write_reg(KING_BG_SCROLL_Y0, 0);
	king_write_reg(KING_BG_SCROLL_X1, 0);
	king_write_reg(KING_BG_SCROLL_Y1, 0);
	LoadPicture();
}
//--------------------------------------------------------------------------------------------------
// InitNt
// Desc		: HuC6261 を決める。パレットと、面の重なり。表示はまだしない
//			: 値の決まりは、HuC6261 のマニュアルの 2.12（HuC6273 を使うとき）
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void InitNt(void)
{
	// 最初の色（0番）は、どの面も透明なところに出る。0 は黒ではなく緑なので、黒を入れておく
	static const unsigned short sTextColor[] = { NT_COLOR(0, 8, 8), COLOR_TEXT, COLOR_SHADOW };
	int i;

	nt_write_palette(PALETTE_TEXT, sTextColor, 3);
	for (i = 0; i < ART_PALETTE_COUNT; i++) {
		nt_write_palette(PALETTE_SPRITE + i * 16, gArtSpritePalette[i], 16);
	}
	for (i = 0; i < ART_SKY_COUNT - 1; i++) {
		// 色1 がこの段の空、色2 が次の段の空、色3 から先は共通
		nt_write_palette(PALETTE_KING + i * 16 + 1, &gArtSky[i], 2);
		nt_write_palette(PALETTE_KING + i * 16 + 3, gArtSceneColor, ART_COLOR_COUNT);
	}
	nt_write_palette(PALETTE_KING + PALETTE_CLOUD * 16 + CLOUD_COLOR, gArtCloudColor, 2);

	nt_write_reg(NT_PALETTE_BASE0, NT_PALETTE_BASE(0, 256));	// HuC6273 のときは、いつもこの値
	nt_write_reg(NT_PALETTE_BASE1, NT_PALETTE_BASE(PALETTE_KING, PALETTE_KING));
	nt_write_reg(NT_PRIORITY0, NT_PRIORITY_SUP(6, 7, 0));		// HuC6273 の重なり。2つを続いた数にする
	nt_write_reg(NT_PRIORITY1, NT_PRIORITY_KING(4, 5, 1, 2));
	nt_write_reg(NT_BLEND, 0);
}
//--------------------------------------------------------------------------------------------------
// LoadSprite
// Desc		: 絵を、テクスチャのメモリに置く。1ワードが1テクセルで、パレットの番号を直に書く
// Param	: 置く X
//			: Y
//			: 絵
//			: 絵の幅（高さも同じ）
//			: ART_PALETTE_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadSprite(int left, int top, const char *dots, int width, int palette)
{
	unsigned short line[ART_CAT_SIZE];
	int color;
	int x;
	int y;

	for (y = 0; y < width; y++) {
		for (x = 0; x < width; x++) {
			color = artDot(*dots++);
			line[x] = (color == 0) ? 0 : (PALETTE_SPRITE + palette * 16 + color);
		}
		aurora_write_texture_unpacked(BANK_ART, TEXEL(left, top + y), line, width);
	}
}
//--------------------------------------------------------------------------------------------------
// LoadFont
// Desc		: 字を、テクスチャのメモリに置く。色1 が字、色2 が右下の影
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadFont(void)
{
	unsigned short line[TILE_DOTS];
	int text;
	int above;
	int shadow;
	int left;
	int top;
	int i;
	int x;
	int y;

	for (i = 0; i < ART_FONT_COUNT; i++) {
		left = (i % FONT_COLUMNS) * TILE_DOTS;
		top = ART_FONT_Y + (i / FONT_COLUMNS) * TILE_DOTS;
		above = 0;
		for (y = 0; y < TILE_DOTS; y++) {
			text = (y < 7) ? (gArtFont[i][y] << 2) : 0;		// 5ドットの字を、左から2ドット目に置く
			shadow = above >> 1;
			for (x = 0; x < TILE_DOTS; x++) {
				line[x] = 0;
				if ((shadow & (0x80 >> x)) != 0) {
					line[x] = PALETTE_TEXT + 2;
				}
				if ((text & (0x80 >> x)) != 0) {
					line[x] = PALETTE_TEXT + 1;
				}
			}
			aurora_write_texture_unpacked(BANK_ART, TEXEL(left, top + y), line, TILE_DOTS);
			above = text;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// FindTile
// Desc		: 景色の文字から、タイルの絵を探す
// Param	: 文字
// Return	: 絵。0 はない（透明）
//--------------------------------------------------------------------------------------------------
static const char *FindTile(char name)
{
	int i;

	for (i = 0; gArtTiles[i].dots != 0; i++) {
		if (gArtTiles[i].name == name) {
			return (gArtTiles[i].dots);
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// LoadPicture
// Desc		: 景色と雲を、1枚ずつの絵にして、KRAM に置く。タイルを並べた形に、点を描いていく
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadPicture(void)
{
	static unsigned short scene[TILE_DOTS][LINE_WORDS];
	static unsigned short cloud[TILE_DOTS][LINE_WORDS];
	const char *sceneDots;
	const char *cloudDots;
	int palette;
	int color;
	int row;
	int column;
	int word;
	int x;
	int y;

	king_fill_kram(KING_KRAM_ADDRESS(0, KRAM_SCENE, 1), 0, LINE_WORDS * 256);
	king_fill_kram(KING_KRAM_ADDRESS(0, KRAM_CLOUD, 1), 0, LINE_WORDS * 256);
	for (row = 0; row < ART_SCENE_H; row++) {
		palette = gArtSceneSky[row] * 16;
		for (column = 0; column < ART_SCENE_W; column++) {
			sceneDots = FindTile(gArtScene[row][column]);
			cloudDots = (gArtCloud[row][column] == ' ') ? 0 : FindTile(gArtCloud[row][column]);
			for (y = 0; y < TILE_DOTS; y++) {
				for (x = 0; x < TILE_DOTS; x++) {
					word = column * (TILE_DOTS / 2) + x / 2;		// 上位バイトが左の点
					scene[y][word] = (scene[y][word] << 8) | (palette + artDot(*sceneDots++));
					color = (cloudDots == 0) ? 0 : artDot(*cloudDots++);
					if (color != 0) {
						color += PALETTE_CLOUD * 16 + CLOUD_COLOR - 1;
					}
					cloud[y][word] = (cloud[y][word] << 8) | color;
				}
			}
		}
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_SCENE + row * TILE_DOTS * LINE_WORDS, 1), scene[0], TILE_DOTS * LINE_WORDS);
		king_write_kram(KING_KRAM_ADDRESS(0, KRAM_CLOUD + row * TILE_DOTS * LINE_WORDS, 1), cloud[0], TILE_DOTS * LINE_WORDS);
	}
}
//--------------------------------------------------------------------------------------------------
// NewSprite
// Desc		: 表の、次の1個をもらう
// Param	: なし
// Return	: 1個分。0 は、いっぱい
//--------------------------------------------------------------------------------------------------
static unsigned short *NewSprite(void)
{
	if (sTableTop == 0) {
		return (0);
	}
	sTableTop--;
	return (sTable[sTableTop]);
}
//--------------------------------------------------------------------------------------------------
// AddSprite
// Desc		: そのままの大きさで描く
// Param	: 左上の X
//			: Y
//			: 大きさ（幅も高さも同じ）
//			: 絵の場所（AURORA_SCT_POS）
//			: AURORA_SCT_FLIP_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddSprite(int x, int y, int size, int source, int flip)
{
	unsigned short *sct;

	sct = NewSprite();
	if (sct == 0) {
		return;
	}
	sct[0] = AURORA_SCT_NORMAL | flip | BANK_ART;
	sct[1] = 0;
	sct[2] = x;
	sct[3] = y;
	sct[4] = AURORA_SCT_SIZE(size, size);
	sct[5] = source;
}
//--------------------------------------------------------------------------------------------------
// AddRotate
// Desc		: 真ん中を中心に、回して、大きさを変えて描く
// Param	: 左上の X（回さないとき）
//			: Y
//			: 絵の大きさ（幅も高さも同じ）
//			: 絵の場所（AURORA_SCT_POS）
//			: AURORA_SCT_FLIP_*
//			: 角度（1周が ANGLE_ONE）
//			: 大きさ（SCALE_ONE が等倍）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddRotate(int x, int y, int size, int source, int flip, int angle, int scale)
{
	unsigned short *sct;
	int box;
	int dx;
	int dy;

	sct = NewSprite();
	if (sct == 0) {
		return;
	}
	// 斜めになっても入る、四角の大きさ（対角線は約1.4倍）
	box = size * scale / SCALE_ONE * 3 / 2;
	x += (size - box) / 2;
	y += (size - box) / 2;

	// 画面で右へ1ドット進むと、絵の上を (dx, dy) 進む。大きく見せるときは、少しずつ進む
	dx = Sin(angle + ANGLE_ONE / 4) * SCALE_ONE / scale;
	dy = Sin(angle) * SCALE_ONE / scale;

	sct[0] = AURORA_SCT_SCAN | flip | BANK_ART;
	sct[1] = 0;
	sct[2] = x;
	sct[3] = y;
	sct[4] = AURORA_SCT_SIZE(box, box);
	sct[5] = source;
	sct[6] = 0;
	sct[7] = AURORA_SCT_SIZE(size, size);
	// 四角の真ん中が、絵の真ん中になるように、四角の左上から始める
	sct[8] = (size * 128 - (box - 1) * (dx - dy) / 2) >> 8;
	sct[9] = (size * 128 - (box - 1) * (dx + dy) / 2) >> 8;
	sct[10] = dx;
	sct[11] = dy;
}
//--------------------------------------------------------------------------------------------------
// AddText
// Desc		: 字の画面を、スプライトにする。最後に呼ぶので、一番奥になる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddText(void)
{
	int no;
	int x;
	int y;

	for (y = 0; y < DRAW_TEXT_H; y++) {
		for (x = 0; x < DRAW_TEXT_W; x++) {
			if (sText[y][x] != 0) {
				no = sText[y][x] - ART_FONT_FIRST;
				AddSprite(x * TILE_DOTS, y * TILE_DOTS, TILE_DOTS,
					AURORA_SCT_POS((no % FONT_COLUMNS) * TILE_DOTS, ART_FONT_Y + (no / FONT_COLUMNS) * TILE_DOTS), 0);
			}
		}
	}
}
//--------------------------------------------------------------------------------------------------
// drawInit
// Desc		: 画面を使えるようにして、景色を出す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawInit(void)
{
	sTableTop = SPRITE_MAX;
	sFrame = 0;
	drawTextClear();

	nt_write_reg(NT_CONTROL, 0);			// 準備ができるまで、何も出さない
	sup_write_reg(0, SUP_CONTROL, 0);		// HuC6270 は使わない
	sup_write_reg(1, SUP_CONTROL, 0);
	InitAurora();
	InitKing();
	InitNt();

	// HuC6273 を出すときも、HuC6270 の BG とスプライトの、両方を表示にする
	nt_write_reg(NT_CONTROL, NT_LINE_263 | NT_DOT_5MHZ | NT_SHOW_BG | NT_SHOW_SPRITE | NT_SHOW_KING0 | NT_SHOW_KING1);
}
//--------------------------------------------------------------------------------------------------
// drawExit
// Desc		: 何も出さない状態に戻す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawExit(void)
{
	nt_write_reg(NT_CONTROL, 0);
	aurora_write_reg(AURORA_RESET, AURORA_HARD_RESET);		// HuC6261 には、HuC6270 がつながる
	king_write_reg(KING_BG_MODE, 0);
	king_write_reg(KING_BG_PRIORITY, 0);
}
//--------------------------------------------------------------------------------------------------
// drawCat
// Desc		: 猫を描く。喜んでいるときは、体を揺らす
// Param	: X
//			: Y
//			: ART_CAT_*
//			: 左向き
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawCat(int x, int y, int pose, int isLeft)
{
	int source;
	int flip;

	source = AURORA_SCT_POS(pose * ART_CAT_SIZE, ART_CAT_Y);
	flip = isLeft ? AURORA_SCT_FLIP_X : 0;
	if (pose == ART_CAT_HAPPY) {
		AddRotate(x, y, ART_CAT_SIZE, source, flip, Sin(sFrame * HAPPY_SPEED) >> HAPPY_SHIFT, SCALE_ONE);
	}
	else {
		AddSprite(x, y, ART_CAT_SIZE, source, flip);
	}
}
//--------------------------------------------------------------------------------------------------
// drawFish
// Desc		: 魚を描く。回りながら落ちる
// Param	: X
//			: Y
//			: DRAW_FISH*
//			: 出てからのフレーム数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawFish(int x, int y, int kind, int time)
{
	AddRotate(x, y, ART_ITEM_SIZE, AURORA_SCT_POS((kind == DRAW_FISH_GOLD) ? ART_GOLD_X : ART_FISH_X, ART_FISH_Y), 0,
		time * FISH_SPIN, SCALE_ONE);
}
//--------------------------------------------------------------------------------------------------
// drawCatch
// Desc		: 取った魚を描く。速く回って、大きくなりながら上がる
// Param	: X
//			: Y
//			: DRAW_FISH*
//			: 取ってからのフレーム数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawCatch(int x, int y, int kind, int time)
{
	AddRotate(x, y - time * CATCH_RISE, ART_ITEM_SIZE,
		AURORA_SCT_POS((kind == DRAW_FISH_GOLD) ? ART_GOLD_X : ART_FISH_X, ART_FISH_Y), 0,
		time * CATCH_SPIN, SCALE_ONE + time * CATCH_GROW);
}
//--------------------------------------------------------------------------------------------------
// drawHeart
// Desc		: ハートを描く
// Param	: X
//			: Y
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawHeart(int x, int y)
{
	AddSprite(x, y, ART_ITEM_SIZE, AURORA_SCT_POS(ART_HEART_X, ART_FISH_Y), 0);
}
//--------------------------------------------------------------------------------------------------
// drawText
// Desc		: 字を書く。消すまで残る
// Param	: X（文字の数）
//			: Y
//			: 字（0x20〜0x5F）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawText(int x, int y, const char *text)
{
	while ((*text != 0) && (x < DRAW_TEXT_W)) {
		sText[y][x] = (*text == ' ') ? 0 : *text;
		text++;
		x++;
	}
}
//--------------------------------------------------------------------------------------------------
// drawTextClear
// Desc		: 字を全部消す
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawTextClear(void)
{
	int x;
	int y;

	for (y = 0; y < DRAW_TEXT_H; y++) {
		for (x = 0; x < DRAW_TEXT_W; x++) {
			sText[y][x] = 0;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// drawUpdate
// Desc		: スプライトを描いて、次の垂直帰線期間に見せる。雲も動かす
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void drawUpdate(void)
{
	int count;

	AddText();
	count = SPRITE_MAX - sTableTop;
	if (count > 0) {
		aurora_write_texture_packed(BANK_TABLE, sTableTop * AURORA_SCT_WORDS * 2, sTable[sTableTop], count * AURORA_SCT_WORDS);
		aurora_write_reg(AURORA_SPRITE_ADDRESS, AURORA_SPRITE_TABLE(BANK_TABLE, sTableTop, count));
		aurora_write_reg(AURORA_SPRITE_CONTROL, AURORA_SPRITE_START(sTableTop, count));
		WaitIrq(AURORA_IRQ_SPRITE_DONE);
	}
	Swap();

	sFrame++;
	king_write_reg(KING_BG_SCROLL_X1, sFrame >> CLOUD_SPEED);
	sTableTop = SPRITE_MAX;
}
