//--------------------------------------------------------------------------------------------------
// File		: sup.h
// Desc		: HuC6270（SUP。スプライトとタイルの画面。2個ある）
// chip は、0 か 1。レジスタは、番号を書いてから、値を書く。割り込みの中でも使うときは、アプリで守ること
// VRAM を続けて書くときに進む幅は、SUP_CONTROL の SUP_STEP_*
// 名前の後ろの < > は、マニュアルでの呼び名
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_SUP_H__
#define	__HUZ_SUP_H__

// 書く
void sup_write_reg(int chip, int reg, unsigned short data);
void sup_write_vram(int chip, int address, const unsigned short *data, int words);
void sup_fill_vram(int chip, int address, unsigned short data, int words);

// 読む。sup_read_status は、読むと、割り込みの印が消える
unsigned short sup_read_status(int chip);
void sup_read_vram(int chip, int address, unsigned short *data, int words);

// レジスタ
#define	SUP_WRITE_ADDRESS	(0x00)	// <R00 MAWR> VRAM に書くアドレス
#define	SUP_READ_ADDRESS	(0x01)	// <R01 MARR> VRAM から読むアドレス
#define	SUP_DATA			(0x02)	// <R02 VWR/VRR> VRAM のデータ
#define	SUP_CONTROL			(0x05)	// <R05 CR>
#define	SUP_RASTER			(0x06)	// <R06 RCR> 割り込みを起こすラスター（表示の一番上が 64）
#define	SUP_SCROLL_X		(0x07)	// <R07 BXR>
#define	SUP_SCROLL_Y		(0x08)	// <R08 BYR>
#define	SUP_MEMORY_WIDTH	(0x09)	// <R09 MWR> BG の広さ
#define	SUP_H_SYNC			(0x0A)	// <R0A HSR>
#define	SUP_H_DISPLAY		(0x0B)	// <R0B HDR>
#define	SUP_V_SYNC			(0x0C)	// <R0C VPR>
#define	SUP_V_DISPLAY		(0x0D)	// <R0D VDR>
#define	SUP_V_END			(0x0E)	// <R0E VCR>
#define	SUP_DMA_CONTROL		(0x0F)	// <R0F DCR>
#define	SUP_DMA_SOURCE		(0x10)	// <R10 SOUR> VRAM の中のコピー
#define	SUP_DMA_DEST		(0x11)	// <R11 DESR>
#define	SUP_DMA_LENGTH		(0x12)	// <R12 LENR> 書くと、コピーが始まる
#define	SUP_SPRITE_TABLE	(0x13)	// <R13 DVSSR> スプライトの表のアドレス。書くと、次の帰線期間に読まれる

// SUP_CONTROL
#define	SUP_IRQ_COLLISION	(0x0001)	// <CC>
#define	SUP_IRQ_OVER		(0x0002)	// <OC> 1ラスターに並べすぎた
#define	SUP_IRQ_RASTER		(0x0004)	// <RC>
#define	SUP_IRQ_VBLANK		(0x0008)	// <VC>
#define	SUP_SHOW_SPRITE		(0x0040)	// <SB>
#define	SUP_SHOW_BG			(0x0080)	// <BB>
#define	SUP_STEP_1			(0x0000)	// <IW>
#define	SUP_STEP_32			(0x0800)	// <IW>
#define	SUP_STEP_64			(0x1000)	// <IW>
#define	SUP_STEP_128		(0x1800)	// <IW>

// SUP_MEMORY_WIDTH
#define	SUP_BG_32X32		(0x0000)
#define	SUP_BG_64X32		(0x0010)
#define	SUP_BG_128X32		(0x0020)
#define	SUP_BG_32X64		(0x0040)
#define	SUP_BG_64X64		(0x0050)
#define	SUP_BG_128X64		(0x0060)

// SUP_DMA_CONTROL
#define	SUP_DMA_IRQ_SPRITE		(0x0001)	// <DSC> スプライトの表を読み終わったら、割り込む
#define	SUP_DMA_IRQ_COPY		(0x0002)	// <DVC>
#define	SUP_DMA_SOURCE_DOWN		(0x0004)	// <SI/D>
#define	SUP_DMA_DEST_DOWN		(0x0008)	// <DI/D>
#define	SUP_DMA_SPRITE_REPEAT	(0x0010)	// <DSR> スプライトの表を、毎フレーム読む

// sup_read_status
#define	SUP_STATUS_COLLISION	(0x0001)	// <CR>
#define	SUP_STATUS_OVER			(0x0002)	// <OR>
#define	SUP_STATUS_RASTER		(0x0004)	// <RR>
#define	SUP_STATUS_SPRITE_DMA	(0x0008)	// <DS>
#define	SUP_STATUS_COPY_DMA		(0x0010)	// <DV>
#define	SUP_STATUS_VBLANK		(0x0020)	// <VD>
#define	SUP_STATUS_BUSY			(0x0040)	// <BSY>

// BG の表の値
#define	SUP_TILE(palette, pattern)	(((palette) << 12) | (pattern))

#endif	// __HUZ_SUP_H__
