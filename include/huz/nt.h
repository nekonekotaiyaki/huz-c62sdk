//--------------------------------------------------------------------------------------------------
// File		: nt.h
// Desc		: HuC6261（NT。画面の合成とパレット）
// レジスタは、番号を書いてから、値を書く。割り込みの中でも使うときは、間に入られないように、アプリで守ること
// 名前の後ろの < > は、マニュアルでの呼び名
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_NT_H__
#define	__HUZ_NT_H__

// 書く
void nt_write_reg(int reg, unsigned short data);
void nt_write_palette(int start, const unsigned short *colors, int count);

// 読む
unsigned short nt_read_reg(int reg);
unsigned short nt_read_status(void);
void nt_read_palette(int start, unsigned short *colors, int count);

// レジスタ
#define	NT_CONTROL			(0x00)	// <R00 CR> 表示する面と、画面の形
#define	NT_PALETTE_ADDRESS	(0x01)	// <R01 CPA>
#define	NT_PALETTE_WRITE	(0x02)	// <R02 CPW>
#define	NT_PALETTE_READ		(0x03)	// <R03 CPR>
#define	NT_PALETTE_BASE0	(0x04)	// <R04 CPO1> HuC6270 の BG とスプライト
#define	NT_PALETTE_BASE1	(0x05)	// <R05 CPO2> KING の BG0 と BG1
#define	NT_PALETTE_BASE2	(0x06)	// <R06 CPO3> KING の BG2 と BG3
#define	NT_PALETTE_BASE3	(0x07)	// <R07 CPO4> HuC6271
#define	NT_PRIORITY0		(0x08)	// <R08 PRI1> HuC6270 と HuC6271
#define	NT_PRIORITY1		(0x09)	// <R09 PRI2> KING
#define	NT_CHROMA_KEY_Y		(0x0A)	// <R0A CKY> HuC6271 の透明にする色。上位バイトが上限、下位バイトが下限
#define	NT_CHROMA_KEY_U		(0x0B)	// <R0B CKU>
#define	NT_CHROMA_KEY_V		(0x0C)	// <R0C CKV>
#define	NT_FIXED_COLOR		(0x0D)	// <R0D CCR> 固定色の面
#define	NT_BLEND			(0x0E)	// <R0E BLE> セロファンの使い方
#define	NT_BLEND_SPRITE		(0x0F)	// <R0F SPBL> セロファンをかける、スプライトのパレット（ビット0〜15）
#define	NT_BLEND1_A			(0x10)	// <R10 BL1A> 係数の1番
#define	NT_BLEND1_B			(0x11)	// <R11 BL1B>
#define	NT_BLEND2_A			(0x12)	// <R12 BL2A> 2番
#define	NT_BLEND2_B			(0x13)	// <R13 BL2B>
#define	NT_BLEND3_A			(0x14)	// <R14 BL3A> 3番
#define	NT_BLEND3_B			(0x15)	// <R15 BL3B>

// NT_CONTROL。HuC6273 は、AURORA_SELECT で、下位の HuC6270（1番）と入れ替わる
#define	NT_LINE_263			(0x0000)
#define	NT_LINE_262			(0x0001)
#define	NT_INTERLACE		(0x0002)
#define	NT_INTERLACE_HALF	(0x0003)	// 1/2 ドットずらす
#define	NT_EXTERNAL_SYNC	(0x0004)
#define	NT_DOT_5MHZ			(0x0000)	// 横 256 ドット
#define	NT_DOT_7MHZ			(0x0008)	// 横 320 ドット
#define	NT_BG_256COLOR		(0x0040)	// HuC6270 の2個を合わせて、256色にする
#define	NT_SPRITE_256COLOR	(0x0080)
#define	NT_SHOW_BG			(0x0100)	// HuC6270 の BG
#define	NT_SHOW_SPRITE		(0x0200)	// HuC6270 のスプライト
#define	NT_SHOW_KING0		(0x0400)
#define	NT_SHOW_KING1		(0x0800)
#define	NT_SHOW_KING2		(0x1000)
#define	NT_SHOW_KING3		(0x2000)
#define	NT_SHOW_RAINBOW		(0x4000)

// 値を組み立てる
#define	NT_PALETTE_BASE(first, second)			((((second) >> 1) << 8) | ((first) >> 1))				// パレットの番号（偶数）
#define	NT_PRIORITY_SUP(bg, sprite, rainbow)	(((rainbow) << 8) | ((sprite) << 4) | (bg))				// 0〜7。大きいほうが手前
#define	NT_PRIORITY_KING(bg0, bg1, bg2, bg3)	(((bg3) << 12) | ((bg2) << 8) | ((bg1) << 4) | (bg0))
#define	NT_COLOR(y, u, v)						(((y) << 8) | ((u) << 4) | (v))							// Y は8ビット、U と V は4ビット。U と V は 8 が真ん中（色なし）

// パレットの 0番の色は、どの面も透明なところに出る。0 は黒ではなく緑になるので、黒なら NT_COLOR(0, 8, 8) を入れておく

// NT_BLEND。面ごとに、使う係数（1〜3。0 なら、かけない）
#define	NT_BLEND_BG(set)		((set) << 0)
#define	NT_BLEND_SPR(set)		((set) << 2)
#define	NT_BLEND_KING0(set)		((set) << 4)
#define	NT_BLEND_KING1(set)		((set) << 6)
#define	NT_BLEND_KING2(set)		((set) << 8)
#define	NT_BLEND_KING3(set)		((set) << 10)
#define	NT_BLEND_RAINBOW(set)	((set) << 12)
#define	NT_BLEND_FIXED			(0x4000)							// 固定色の面を使う
#define	NT_BLEND_FRONT			(0x8000)							// 固定色を手前に置く（なければ奥）
#define	NT_BLEND_RATE(y, u, v)	(((y) << 8) | ((u) << 4) | (v))	// 係数。0〜8（/8）

// nt_read_status
#define	NT_STATUS_RASTER(status)	(((status) >> 5) & 0x1FF)	// 今のラスター
#define	NT_STATUS_ODD				(0x4000)
#define	NT_STATUS_BLANK				(0x8000)

#endif	// __HUZ_NT_H__
