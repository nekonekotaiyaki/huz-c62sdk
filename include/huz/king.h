//--------------------------------------------------------------------------------------------------
// File		: king.h
// Desc		: HuC6272（KING）。5つの部品が入っている
//   KING_SCSI_* : CD-ROM ドライブ
//   KING_KRAM_* : KRAM（1Mバイト。512Kバイトのページが2つ、その中に256Kバイトのバンクが2つ）
//   KING_BG_*   : BG の4面
//   KING_KR_*   : HuC6271（RAINBOW）への転送
//   KING_KS_*   : HuC6230（SOUND BOX）の ADPCM への転送
//
// レジスタは、番号を書いてから、値を書く。番号の口は1つで、5つの部品が一緒に使う。割り込みの中でも使うときは、
// 割り込みの初めに KING_STATUS_REG(king_read_status()) で今の番号を控えて、終わりに king_select_reg で戻すこと
// 名前の後ろの < > は、マニュアルでの呼び名
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_KING_H__
#define	__HUZ_KING_H__

// 書く。32ビットのレジスタには、[32] と書いてある
void king_write_reg(int reg, unsigned short data);
void king_write_reg32(int reg, unsigned long data);
void king_select_reg(int reg);

// 読む。割り込みの印が消えるので、読むのは1か所だけにするとよい
unsigned short king_read_reg(int reg);
unsigned long king_read_reg32(int reg);
unsigned long king_read_status(void);

// KRAM。address は、KING_KRAM_ADDRESS で作る
void king_write_kram(unsigned long address, const unsigned short *data, int words);
void king_read_kram(unsigned long address, unsigned short *data, int words);
void king_fill_kram(unsigned long address, unsigned short data, int words);

// SCSI。相手を選ぶことと、1バイトずつの受け渡しだけをする。命令の意味は見ない。終わるまで戻らない
// 順番は、命令を送る → データを読む（あれば）→ 状態を読む。返事がないときは、バスをリセットして、KING_SCSI_ERROR
int king_scsi_send_command(int id, const unsigned char *cdb, int size);
int king_scsi_read_data(unsigned char *data, int size);
int king_scsi_read_status(void);

// レジスタ: SCSI
#define	KING_SCSI_DATA			(0x00)	// <R00 出力データ／カレントデータ>
#define	KING_SCSI_INITIATOR		(0x01)	// <R01 イニシエータコマンド>
#define	KING_SCSI_MODE			(0x02)	// <R02 モード>
#define	KING_SCSI_TARGET		(0x03)	// <R03 ターゲットコマンド>
#define	KING_SCSI_BUS			(0x04)	// <R04 カレントバスステータス> 読むだけ
#define	KING_SCSI_BUS_STATUS	(0x05)	// <R05 DMAセンド／バス＆ステータス>
#define	KING_SCSI_INPUT			(0x06)	// <R06 インプットデータ> 読むだけ
#define	KING_SCSI_DMA_RECEIVE	(0x07)	// <R07 イニシエータ受信／リセット割り込み> 書くと、受け取りが始まる。読むと、割り込みが消える
#define	KING_SCSI_SUBCODE		(0x08)	// <R08 サブコード制御／データ>
#define	KING_SCSI_DMA_ADDRESS	(0x09)	// <R09 DMAスタートアドレス> [32] KRAM のアドレス
#define	KING_SCSI_DMA_COUNT		(0x0A)	// <R0A DMAバイトカウント> [32] バイト数
#define	KING_SCSI_DMA_CONTROL	(0x0B)	// <R0B DMA制御>

// レジスタ: KRAM
#define	KING_KRAM_READ_ADDRESS	(0x0C)	// <R0C ARR> [32]
#define	KING_KRAM_WRITE_ADDRESS	(0x0D)	// <R0D AWR> [32]
#define	KING_KRAM_DATA			(0x0E)	// <R0E>
#define	KING_KRAM_PAGE			(0x0F)	// <R0F> 4つの部品のページを、1度に決める
#define	KING_KRAM_MODE			(0x61)	// <R61>

// レジスタ: BG
#define	KING_BG_MODE			(0x10)	// <R10> 面ごとの、色の数
#define	KING_BG_PRIORITY		(0x12)	// <R12 プライオリティ> 面の重なり
#define	KING_BG_PROGRAM_ADDRESS	(0x13)	// <R13 MPAR> マイクロプログラム
#define	KING_BG_PROGRAM_DATA	(0x14)	// <R14 MPDR>
#define	KING_BG_PROGRAM_CONTROL	(0x15)	// <R15 MPCR>
#define	KING_BG_WRAP			(0x16)	// <R16 SSCR> 面ごとに、端で折り返す（ビット0〜3）
#define	KING_BG_BAT0			(0x20)	// <R20> アドレスは、どれも 1024 ワード単位
#define	KING_BG_CG0				(0x21)	// <R21>
#define	KING_BG_SUB_BAT0		(0x22)	// <R22> 副画面があるのは、BG0 だけ
#define	KING_BG_SUB_CG0			(0x23)	// <R23>
#define	KING_BG_BAT1			(0x24)	// <R24>
#define	KING_BG_CG1				(0x25)	// <R25>
#define	KING_BG_BAT2			(0x28)	// <R28>
#define	KING_BG_CG2				(0x29)	// <R29>
#define	KING_BG_BAT3			(0x2A)	// <R2A>
#define	KING_BG_CG3				(0x2B)	// <R2B>
#define	KING_BG_SIZE0			(0x2C)	// <R2C>
#define	KING_BG_SIZE1			(0x2D)	// <R2D>
#define	KING_BG_SIZE2			(0x2E)	// <R2E>
#define	KING_BG_SIZE3			(0x2F)	// <R2F>
#define	KING_BG_SCROLL_X0		(0x30)	// <R30 BSX0>
#define	KING_BG_SCROLL_Y0		(0x31)	// <R31 BSY0>
#define	KING_BG_SCROLL_X1		(0x32)	// <R32 BSX1>
#define	KING_BG_SCROLL_Y1		(0x33)	// <R33 BSY1>
#define	KING_BG_SCROLL_X2		(0x34)	// <R34 BSX2>
#define	KING_BG_SCROLL_Y2		(0x35)	// <R35 BSY2>
#define	KING_BG_SCROLL_X3		(0x36)	// <R36 BSX3>
#define	KING_BG_SCROLL_Y3		(0x37)	// <R37 BSY3>
#define	KING_BG_AFFINE_A		(0x38)	// <R38 AFINA> 回転と拡大。BG0 だけ
#define	KING_BG_AFFINE_B		(0x39)	// <R39 AFINB>
#define	KING_BG_AFFINE_C		(0x3A)	// <R3A AFINC>
#define	KING_BG_AFFINE_D		(0x3B)	// <R3B AFIND>
#define	KING_BG_AFFINE_X		(0x3C)	// <R3C AFINX0> 中心
#define	KING_BG_AFFINE_Y		(0x3D)	// <R3D AFINY0>

// レジスタ: KR
#define	KING_KR_CONTROL	(0x40)	// <R40>
#define	KING_KR_ADDRESS	(0x41)	// <R41> [32] KRAM のアドレス
#define	KING_KR_START	(0x42)	// <R42> 始めるラスター
#define	KING_KR_BLOCKS	(0x43)	// <R43> 16ラスターのブロックの数
#define	KING_KR_RASTER	(0x44)	// <R44> 割り込みを起こすラスター（0〜262）

// レジスタ: KS。0 と 1 は、ADPCM のチャンネル
#define	KING_KS_CONTROL	(0x50)	// <R50 再生モード>
#define	KING_KS_BUFFER0	(0x51)	// <R51 転送制御#1>
#define	KING_KS_BUFFER1	(0x52)	// <R52 転送制御#2>
#define	KING_KS_STATUS	(0x53)	// <R53>
#define	KING_KS_START0	(0x58)	// <R58 スタートアドレス#1> 256ワード単位
#define	KING_KS_END0	(0x59)	// <R59 エンドアドレス#1> [32]
#define	KING_KS_HALF0	(0x5A)	// <R5A ハーフアドレス#1>
#define	KING_KS_START1	(0x5C)	// <R5C スタートアドレス#2>
#define	KING_KS_END1	(0x5D)	// <R5D エンドアドレス#2> [32]
#define	KING_KS_HALF1	(0x5E)	// <R5E ハーフアドレス#2>

// KRAM のアドレス（0〜0x3FFFF ワード）。step は、1ワードごとに進む数（ふつうは 1。負の数もよい）
// 1ページは、0x20000 ワードのバンク2つ。続けて読み書きしても、バンクはまたがずに、同じバンクの先頭に戻る
#define	KING_KRAM_ADDRESS(page, address, step)	(((unsigned long)(page) << 31) | (((unsigned long)(step) & 0x3FF) << 18) | (address))

// KING_KRAM_PAGE。書かなかった部品は、ページ0 になる
#define	KING_PAGE_SCSI	(0x0001)	// <SCP>
#define	KING_PAGE_BG	(0x0010)	// <BGP>
#define	KING_PAGE_KS	(0x0100)	// <SOP>
#define	KING_PAGE_KR	(0x1000)	// <RAP>

// KING_BG_MODE。面ごとの値を KING_BG_PLANE でずらして、足す
#define	KING_BG_PLANE(plane, mode)	((mode) << ((plane) * 4))
#define	KING_BG_OFF					(0x0)
#define	KING_BG_4COLOR				(0x1)
#define	KING_BG_16COLOR				(0x2)
#define	KING_BG_256COLOR			(0x3)
#define	KING_BG_64K					(0x4)						// 64K色。パレットなし
#define	KING_BG_16M					(0x5)						// 16M色。パレットなし
#define	KING_BG_USE_BAT				(0x8)						// BAT を使う（足す）

// KING_BG_PRIORITY
#define	KING_BG_ORDER(plane, order)	((order) << ((plane) * 3))	// 1〜4。0 なら、処理しない
#define	KING_BG_ROTATE				(0x1000)					// <RSW> BG0 を回転面にする

// KING_BG_PROGRAM_CONTROL
#define	KING_BG_PROGRAM_RUN	(0x0001)	// <MPSW>

// KING_BG_SIZE*。大きさは、2の何乗か（256 なら 8）
#define	KING_BG_SIZE(w, h)		(((w) << 4) | (h))
#define	KING_BG_SUB_SIZE(w, h)	(((w) << 12) | ((h) << 8))	// BG0 の副画面

// KING_KR_CONTROL
// ラスター割り込みは、KING_KR_IRQ_RASTER を下ろしてから king_read_status を呼ぶと、消える。そのあと、また立てる
#define	KING_KR_ENABLE		(0x0001)	// <REN>
#define	KING_KR_IRQ_RASTER	(0x0002)	// <RINT>

// KING_KS_CONTROL
#define	KING_KS_ENABLE0	(0x0001)	// <READ EN#1>
#define	KING_KS_ENABLE1	(0x0002)	// <READ EN#2>
#define	KING_KS_32KHZ	(0x0000)	// <DIV>
#define	KING_KS_16KHZ	(0x0004)	// <DIV>
#define	KING_KS_8KHZ	(0x0008)	// <DIV>
#define	KING_KS_4KHZ	(0x000C)	// <DIV>

// KING_KS_BUFFER*
#define	KING_KS_RING		(0x0001)	// <RING BUF> 終わったら、先頭に戻る
#define	KING_KS_IRQ_END		(0x0002)	// <BUF END>
#define	KING_KS_IRQ_HALF	(0x0004)	// <BUF HALF>

// KING_KS_STATUS
#define	KING_KS_END0_DONE	(0x0001)	// <SOUND END#1>
#define	KING_KS_HALF0_DONE	(0x0002)	// <SOUND HALF#1>
#define	KING_KS_END1_DONE	(0x0004)	// <SOUND END#2>
#define	KING_KS_HALF1_DONE	(0x0008)	// <SOUND HALF#2>

// KING_SCSI_DMA_CONTROL
#define	KING_SCSI_DMA_ENABLE	(0x0001)	// <DMA EBL>
#define	KING_SCSI_DMA_IRQ		(0x0002)	// <DMA INT>

// king_read_status
#define	KING_STATUS_REG(status)	((int)((status) & 0x7F))	// 今選んでいるレジスタの番号
#define	KING_STATUS_KS			(0x0400)
#define	KING_STATUS_RASTER		(0x0800)
#define	KING_STATUS_SUBCODE		(0x1000)
#define	KING_STATUS_SCSI_DMA	(0x2000)
#define	KING_STATUS_SCSI		(0x4000)

// king_scsi_* の戻り値
#define	KING_SCSI_ERROR	(-1)	// 相手がいない、返事がない

#endif	// __HUZ_KING_H__
