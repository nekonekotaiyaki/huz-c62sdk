//--------------------------------------------------------------------------------------------------
// File		: aurora.h
// Desc		: HuC6273（AURORA。3D とスプライト）
// 仕事の頼み方は、3つある
//   AURORA_*（レジスタ）    : aurora_write_reg で、すぐに書く
//   AURORA_CMD_*（コマンド）: aurora_send_command で、列に並べる。TE と PE への設定も、これで送る
//   テクスチャのメモリ      : aurora_write_texture_* で、直に書く
// 名前の後ろの < > は、マニュアルでの呼び名
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_AURORA_H__
#define	__HUZ_AURORA_H__

// レジスタ
void aurora_write_reg(int reg, unsigned short data);
unsigned short aurora_read_reg(int reg);

// コマンドの列を送る。空きを待ちながら、words 個を順に書くだけ。中身は見ない
void aurora_send_command(const unsigned short *command, int words);

// テクスチャのメモリに置いたコマンドの列（マクロ）を動かす。CPU は待たない
void aurora_run_command(int bank, int address, int words);

// その場で組み立てたコマンドの、長さを入れる。head は先頭の語、p は最後の語の次
void aurora_end_command(unsigned short *head, const unsigned short *p);

// テクスチャのメモリに、直に書く。1バンクは 256x256 テクセルで、1テクセルは 9ビット
//   packed   : 1語で 2テクセル。下位8ビットずつ（偶数番目が下位バイト）で、最上位の1ビットには触らない
//              コマンドの列とスプライトの表は、こちらで置く。address は 0〜0xFFFE（テクセルの番号と同じ）
//   unpacked : 1語で 1テクセル。9ビット全部。絵は、こちらで置く。address は 0〜0x1FFFE（テクセルの番号の2倍）
void aurora_write_texture_packed(int bank, int address, const unsigned short *data, int words);
void aurora_write_texture_unpacked(int bank, int address, const unsigned short *data, int words);

// レジスタ
#define	AURORA_FIFO					(0x00)				// <Command FIFO port> 書くと、コマンドの列に入る
#define	AURORA_FIFO_STATUS			(0x00)				// <Command FIFO status> 読むと、空いているワード数
#define	AURORA_FIFO_CONTROL			(0x04)				// <Command FIFO control>
#define	AURORA_MACRO_BANK			(0x06)				// <CMT bank select> メモリに置いたコマンドの列（マクロ）
#define	AURORA_MACRO_ADDRESS		(0x08)				// <CMT start address>
#define	AURORA_MACRO_COUNT			(0x0A)				// <CMT count> 書くと、始まる
#define	AURORA_IRQ_MASK				(0x0C)				// <Interrupt mask>
#define	AURORA_IRQ_CLEAR			(0x0E)				// <Interrupt clear>
#define	AURORA_IRQ_STATUS			(0x10)				// <Interrupt status>
#define	AURORA_READ_BACK			(0x12)				// <Read back> 読み出しコマンドの結果
#define	AURORA_H_TIMING				(0x14)				// <Horizontal timing>
#define	AURORA_V_TIMING				(0x16)				// <Vertical timing>
#define	AURORA_SPRITE_ADDRESS		(0x18)				// <SCT address>
#define	AURORA_SPRITE_CONTROL		(0x1A)				// <Sprite control> 書くと、始まる
#define	AURORA_COLLISION0			(0x1C)				// <Collision detection result 0> スプライトの当たり判定の結果
#define	AURORA_COLLISION1			(0x1E)				// <Collision detection result 1>
#define	AURORA_SPRITE_CLIP_LEFT		(0x20)				// <SP window clip X left>
#define	AURORA_SPRITE_CLIP_TOP		(0x22)				// <SP window clip Y top>
#define	AURORA_SPRITE_CLIP_RIGHT	(0x24)				// <SP window clip X right>
#define	AURORA_SPRITE_CLIP_BOTTOM	(0x26)				// <SP window clip Y bottom>
#define	AURORA_MISC_STATUS			(0x28)				// <Misc. status>
#define	AURORA_ERROR_STATUS			(0x2A)				// <Error status>
#define	AURORA_DISPLAY_CONTROL		(0x2C)				// <Display control>
#define	AURORA_RESET				(0x2E)				// <Status control> 書くだけ
#define	AURORA_CONFIG				(0x2E)				// <Config> 読むだけ
#define	AURORA_TE_CODE_CONTROL		(0x30)				// <TE code control>
#define	AURORA_TE_CODE_ADDRESS		(0x32)				// <TE code address>
#define	AURORA_RASTER_HIT			(0x3C)				// <Raster hit>
#define	AURORA_RESULT(n)			(0x60 + ((n) << 1))	// <Result> 行列の計算の結果。0〜15

// コマンドの形: 先頭の語、データ、終わりの印
// 終わりの印は、AURORA_MISC_STATUS に AURORA_NO_END_WORD を書いておけば、いらない
#define	AURORA_COMMAND(command, words)	((command) | ((words) + 1))		// 先頭の語。words は、データのワード数（254 まで）
#define	AURORA_END						(0xBEEF)						// 終わりの印

// 図形のコマンド。後ろの AURORA_VERTEX_* から1つを足す
#define	AURORA_CMD_TRIANGLE_STRIP	(0x1000)
#define	AURORA_CMD_TRIANGLE_LIST	(0x2000)
#define	AURORA_CMD_POLY_LINE		(0x3000)
#define	AURORA_CMD_LINE_LIST		(0x4000)

// 頂点のデータの並び（c 色、u v テクスチャ、x y z 座標、n 頂点の法線、f 面の法線）
#define	AURORA_VERTEX_C		(0x0000)	// [c x y z]
#define	AURORA_VERTEX_C_N	(0x0100)	// [c x y z nx ny nz]
#define	AURORA_VERTEX_C_F	(0x0200)	// [x y z]… の、面の最後の頂点だけ [c x y z fx fy fz]
#define	AURORA_VERTEX_T		(0x0400)	// [u v x y z]
#define	AURORA_VERTEX_T_N	(0x0500)	// [u v x y z nx ny nz]
#define	AURORA_VERTEX_T_F	(0x0600)	// [u v x y z]… の、面の最後の頂点だけ、後ろに [fx fy fz]
#define	AURORA_VERTEX_D		(0x0800)	// [x y z]。色は AURORA_TE_DEFAULT_COLOR
#define	AURORA_VERTEX_D_N	(0x0900)	// [x y z nx ny nz]
#define	AURORA_VERTEX_D_F	(0x0A00)	// [x y z]… の、面の最後の頂点だけ、後ろに [fx fy fz]

// 絵のコマンド
#define	AURORA_CMD_PUT_IMAGE	(0x6000)	// 画面へ
#define	AURORA_CMD_PUT_TEXTURE	(0x6100)	// テクスチャのメモリへ
#define	AURORA_CMD_PUT_IMAGE_Z	(0x6200)	// 画面へ。奥行き付き
#define	AURORA_CMD_READ_PIXEL	(0x7000)	// [x y]。結果は AURORA_READ_BACK
#define	AURORA_CMD_READ_TEXTURE	(0x7100)
#define	AURORA_CMD_FILL			(0xA000)	// [左 上 右 下 色 奥行き]

// 計算と同期のコマンド。計算は、AURORA_TE_SOURCE_MATRIX に、データを掛ける
#define	AURORA_CMD_VERTEX_TEST		(0xA100)
#define	AURORA_CMD_TE_SYNC			(0xA200)	// ここまで進んだら、AURORA_IRQ_TE_SYNC が立つ
#define	AURORA_CMD_MUL_VECTOR		(0xA300)	// [x y z] 小数点の下 15 ビット
#define	AURORA_CMD_MUL_4X4_15		(0xA400)	// [4x4] 小数点の下 15 ビット
#define	AURORA_CMD_MUL_3X3_15		(0xA500)	// [3x3]
#define	AURORA_CMD_MUL_4X4_7		(0xA600)	// [4x4] 小数点の下 7 ビット
#define	AURORA_CMD_MUL_3X3_7		(0xA700)	// [3x3]
#define	AURORA_CMD_COPY_TO_SOURCE	(0xA800)	// 計算の結果を、次の計算の元へ
#define	AURORA_CMD_COPY_TO_OBJECT	(0xA900)	// 計算の結果を、座標の行列へ
#define	AURORA_CMD_COPY_TO_NORMAL	(0xAA00)	// 計算の結果を、法線の行列へ
#define	AURORA_CMD_COPY_TO_RESULT	(0xAB00)	// 計算の結果を、AURORA_RESULT へ
#define	AURORA_CMD_SOURCE_TO_RESULT	(0xAC00)
#define	AURORA_CMD_RESULT_TO_SOURCE	(0xAD00)
#define	AURORA_CMD_COPY_TO_LIGHT1	(0xAE00)
#define	AURORA_CMD_COPY_TO_LIGHT2	(0xAF00)

// TE（座標と光の計算）のコマンド。後ろの AURORA_TE_* から1つを足す
#define	AURORA_CMD_WRITE_TE	(0x8000)
#define	AURORA_CMD_READ_TE	(0xC000)	// [AURORA_TE_NO_*]。何も足さない。結果は AURORA_READ_BACK

// TE のレジスタ（まとめて書く単位）
#define	AURORA_TE_OBJECT_MATRIX		(0x0000)	// [4x4] 座標の行列
#define	AURORA_TE_NORMAL_MATRIX		(0x0100)	// [3x3] 法線の行列
#define	AURORA_TE_LIGHT1			(0x0200)	// [x y z] 光の向き
#define	AURORA_TE_LIGHT2			(0x0300)	// [x y z]
#define	AURORA_TE_LIGHT_RATE		(0x0400)	// [環境光 拡散1 拡散2 反射1 反射2]
#define	AURORA_TE_CONTROL			(0x0600)	// [下のビットの組み合わせ]
#define	AURORA_TE_CLIP				(0x0700)	// [左 上 右 下]
#define	AURORA_TE_WINDOW			(0x0800)	// [X倍率 X位置 Y倍率 Y位置]
#define	AURORA_TE_MESH				(0x0900)	// [網目の形]
#define	AURORA_TE_SOURCE_MATRIX		(0x0A00)	// [4x4] 計算の元の行列
#define	AURORA_TE_SOURCE_6			(0x0B00)	// [6個] 計算の元の行列の、先頭の6個だけ
#define	AURORA_TE_TEXTURE_OFFSET	(0x0C00)	// [u v]
#define	AURORA_TE_DEFAULT_COLOR		(0x0D00)	// [色]
#define	AURORA_TE_SINGLE			(0x0F00)	// [AURORA_TE_NO_* 値] 1個だけ書く

// AURORA_TE_CONTROL のビット
#define	AURORA_TE_IC_MODE		(0x0001)	// <ICM>
#define	AURORA_TE_FLIP_NORMAL	(0x0002)	// <NNF>
#define	AURORA_TE_CULL_BACK		(0x0004)	// <BCE> 裏向きの面を描かない
#define	AURORA_TE_SKIP_CHECK	(0x0008)	// <SOVF> 画面の外の検査を省いて、速くする
#define	AURORA_TE_SPECULAR_ON	(0x0010)	// <SPEN>
#define	AURORA_TE_LIGHT_ON		(0x0020)	// <LTEN>
#define	AURORA_TE_MESH_OFF		(0x0100)	// <MSH>
#define	AURORA_TE_REJECT		(0x0200)	// <RJM>

// TE のレジスタ（1個ずつの番号）。AURORA_TE_SINGLE と AURORA_CMD_READ_TE の、データに書く
#define	AURORA_TE_NO_OBJECT_00		(2)		// 座標の行列。行と列
#define	AURORA_TE_NO_OBJECT_01		(4)
#define	AURORA_TE_NO_OBJECT_02		(12)
#define	AURORA_TE_NO_OBJECT_03		(14)
#define	AURORA_TE_NO_OBJECT_10		(16)
#define	AURORA_TE_NO_OBJECT_11		(20)
#define	AURORA_TE_NO_OBJECT_12		(22)
#define	AURORA_TE_NO_OBJECT_13		(30)
#define	AURORA_TE_NO_OBJECT_20		(32)
#define	AURORA_TE_NO_OBJECT_21		(34)
#define	AURORA_TE_NO_OBJECT_22		(38)
#define	AURORA_TE_NO_OBJECT_23		(40)
#define	AURORA_TE_NO_OBJECT_30		(48)
#define	AURORA_TE_NO_OBJECT_31		(50)
#define	AURORA_TE_NO_OBJECT_32		(52)
#define	AURORA_TE_NO_OBJECT_33		(54)
#define	AURORA_TE_NO_NORMAL_00		(56)	// 法線の行列
#define	AURORA_TE_NO_NORMAL_01		(58)
#define	AURORA_TE_NO_NORMAL_02		(60)
#define	AURORA_TE_NO_NORMAL_10		(62)
#define	AURORA_TE_NO_NORMAL_11		(64)
#define	AURORA_TE_NO_NORMAL_12		(66)
#define	AURORA_TE_NO_NORMAL_20		(68)
#define	AURORA_TE_NO_NORMAL_21		(70)
#define	AURORA_TE_NO_NORMAL_22		(72)
#define	AURORA_TE_NO_LIGHT1_X		(74)	// 光の向き
#define	AURORA_TE_NO_LIGHT1_Y		(76)
#define	AURORA_TE_NO_LIGHT1_Z		(78)
#define	AURORA_TE_NO_LIGHT2_X		(80)
#define	AURORA_TE_NO_LIGHT2_Y		(82)
#define	AURORA_TE_NO_LIGHT2_Z		(84)
#define	AURORA_TE_NO_AMBIENT		(55)	// 光の強さ
#define	AURORA_TE_NO_DIFFUSE1		(57)
#define	AURORA_TE_NO_DIFFUSE2		(59)
#define	AURORA_TE_NO_SPECULAR1		(61)
#define	AURORA_TE_NO_SPECULAR2		(63)
#define	AURORA_TE_NO_CLIP_LEFT		(65)
#define	AURORA_TE_NO_CLIP_TOP		(67)
#define	AURORA_TE_NO_CLIP_RIGHT		(69)
#define	AURORA_TE_NO_CLIP_BOTTOM	(71)
#define	AURORA_TE_NO_SCALE_X		(75)
#define	AURORA_TE_NO_OFFSET_X		(77)
#define	AURORA_TE_NO_SCALE_Y		(79)
#define	AURORA_TE_NO_OFFSET_Y		(81)
#define	AURORA_TE_NO_MESH			(73)
#define	AURORA_TE_NO_OFFSET_U		(86)
#define	AURORA_TE_NO_OFFSET_V		(88)
#define	AURORA_TE_NO_DEFAULT_COLOR	(90)
#define	AURORA_TE_NO_SOURCE_00		(97)	// 計算の元の行列
#define	AURORA_TE_NO_SOURCE_01		(99)
#define	AURORA_TE_NO_SOURCE_02		(101)
#define	AURORA_TE_NO_SOURCE_03		(103)
#define	AURORA_TE_NO_SOURCE_10		(105)
#define	AURORA_TE_NO_SOURCE_11		(107)
#define	AURORA_TE_NO_SOURCE_12		(109)
#define	AURORA_TE_NO_SOURCE_13		(111)
#define	AURORA_TE_NO_SOURCE_20		(113)
#define	AURORA_TE_NO_SOURCE_21		(115)
#define	AURORA_TE_NO_SOURCE_22		(117)
#define	AURORA_TE_NO_SOURCE_23		(119)
#define	AURORA_TE_NO_SOURCE_30		(121)
#define	AURORA_TE_NO_SOURCE_31		(123)
#define	AURORA_TE_NO_SOURCE_32		(125)
#define	AURORA_TE_NO_SOURCE_33		(127)
#define	AURORA_TE_NO_CONTROL		(255)

// PE（点を打つところ）のコマンド。後ろの AURORA_PE_* から1つを足す
#define	AURORA_CMD_WRITE_PE		(0x9000)		// [値]
#define	AURORA_CMD_READ_PE		(0xD000)		// データなし。結果は AURORA_READ_BACK
#define	AURORA_CMD_WRITE_LUT	(0xE000)		// オーバーレイの色の表。AURORA_LUT で番号を足す。[色]
#define	AURORA_CMD_READ_LUT		(0xF000)
#define	AURORA_LUT(index)		((index) << 8)	// 1〜15。0 は透明なので、書かない

// PE のレジスタ
#define	AURORA_PE_TEXTURE		(0x0000)	// <Texture select> 使うテクスチャのバンク（0〜31）
#define	AURORA_PE_TARGET		(0x0100)	// <Target>
#define	AURORA_PE_MASK			(0x0200)	// <Mask> 書き込む色のビット
#define	AURORA_PE_CONTROL		(0x0300)	// <PE control>
#define	AURORA_PE_CLEAR_Z		(0x0400)	// <Clear Z value>
#define	AURORA_PE_FRAME_CONTROL	(0x0500)	// <Frame control> 画面の切り替え
#define	AURORA_PE_CLEAR_COLOR	(0x0600)	// <Clear color value>
#define	AURORA_PE_IC_MASK		(0x0700)	// <I-C mask> 色12ビットの、明るさ（I）と色（C）の分け方
#define	AURORA_PE_FLASH_VALUE	(0x0800)	// <Flash IC value>
#define	AURORA_PE_CLEAR_TEXTURE	(0x0900)	// <Clear texture select> 背景にするテクスチャのバンク
#define	AURORA_PE_CLEAR_MASK	(0x0A00)	// <Clear mask>
#define	AURORA_PE_BACK_X		(0x0B00)	// <CWT X offset> 背景にするテクスチャの位置（0〜511）と、下のビット
#define	AURORA_PE_BACK_Y		(0x0C00)	// <CWT Y offset> 位置（0〜255）と、下のビット

// AURORA_PE_TARGET のビット
#define	AURORA_PE_READ_Z		(0x0001)	// <RBSEL> 読み出しコマンドで、色の代わりに奥行きを読む
#define	AURORA_PE_WRITE_COLOR	(0x0002)	// <WBEN>
#define	AURORA_PE_WRITE_Z		(0x0004)	// <WBEN>

// AURORA_PE_CONTROL のビット
#define	AURORA_PE_FLASH_COLOR			(0x0001)	// <FLSHC>
#define	AURORA_PE_FLASH_INTENSITY		(0x0002)	// <FLSHI>
#define	AURORA_PE_FOG_REVERSE			(0x0004)	// <RFOG>
#define	AURORA_PE_FOG					(0x0008)	// <FOG>
#define	AURORA_PE_TEXTURE_LIGHT_MODE	(0x0010)	// <TLM>
#define	AURORA_PE_TEXTURE_LIGHT			(0x0020)	// <TLEN>
#define	AURORA_PE_DITHER_OFF			(0x0040)	// <DZD>
#define	AURORA_PE_SYNC					(0x0080)	// <PES>
#define	AURORA_PE_OVERLAY				(0x0100)	// <OLEN>
#define	AURORA_PE_Z_ALWAYS				(0x0200)	// <ZCAT> 奥行きを比べずに、いつも描く
#define	AURORA_PE_COLOR_12BIT			(0x0400)	// <C12M>
#define	AURORA_PE_WIDE					(0x0800)	// <WDM>
#define	AURORA_PE_SHADOW				(0x1000)	// <SDW>
#define	AURORA_PE_SHADOW_REVERSE		(0x2000)	// <RSDW>
#define	AURORA_PE_FOG_WITHOUT_Z			(0x4000)	// <FWOZ>
#define	AURORA_PE_SHADOW_SHIFT			(0x8000)	// <SSFT>

// AURORA_PE_FRAME_CONTROL のビット
// 切り替えと消去が終わるまで、次に AURORA_PE_FRAME_CONTROL を書くコマンドは待たされる。終わったことを知るには、
// 0（何もしない切り替え）を書いてから、AURORA_PE_SYNC を頼む <Appendix A>
#define	AURORA_PE_SWAP			(0x0001)	// <SWP> 切り替える
#define	AURORA_PE_SHOW_0		(0x0000)	// <BSL> バッファ0 を見せる
#define	AURORA_PE_SHOW_1		(0x0002)	// <BSL>
#define	AURORA_PE_SHOW_OTHER	(0x0004)	// <BSL> 入れ替える。ふつうはこれ
#define	AURORA_PE_SHOW_SAME		(0x0006)	// <BSL> 入れ替えない
#define	AURORA_PE_SWAP_VBLANK	(0x0008)	// <SWV> 帰線期間を待つ。なければ、次の行で切り替える

// AURORA_PE_IC_MASK の値
#define	AURORA_PE_I6C3		(0x0FC7)	// 明るさ6ビット、色3ビット
#define	AURORA_PE_I5C4		(0x0F8F)
#define	AURORA_PE_I4C5		(0x0F1F)
#define	AURORA_PE_I3C6		(0x0E3F)
#define	AURORA_PE_IC_12BIT	(0x0FFF)	// 分けない

// AURORA_PE_BACK_X、AURORA_PE_BACK_Y のビット
#define	AURORA_PE_BACK_X_4BANK	(0x0000)	// <XBS> 横に並べるバンクの数
#define	AURORA_PE_BACK_X_1BANK	(0x2000)	// <XBS>
#define	AURORA_PE_BACK_X_2BANK	(0x4000)	// <XBS>
#define	AURORA_PE_BACK_X_WRAP	(0x8000)	// <XWE> 端で折り返す
#define	AURORA_PE_BACK_Y_2BANK	(0x0000)	// <YBS>
#define	AURORA_PE_BACK_Y_1BANK	(0x2000)	// <YBS>
#define	AURORA_PE_BACK_Y_WRAP	(0x8000)	// <YWE>

// AURORA_IRQ_*
#define	AURORA_IRQ_FRAME_SYNC		(0x0002)	// <FSY>
#define	AURORA_IRQ_FIFO_OVER		(0x0004)	// <OVF>
#define	AURORA_IRQ_FIFO_FULL		(0x0008)	// <AFL> もうすぐいっぱい
#define	AURORA_IRQ_COMMAND_ERROR	(0x0010)	// <CSE>
#define	AURORA_IRQ_FIFO_EMPTY		(0x0020)	// <AEMP> もうすぐ空
#define	AURORA_IRQ_PE_SYNC			(0x0040)	// <PESYNC>
#define	AURORA_IRQ_MACRO_DONE		(0x0080)	// <CMDONE>
#define	AURORA_IRQ_SPRITE_DONE		(0x0100)	// <SPDONE>
#define	AURORA_IRQ_TE_SYNC			(0x0200)	// <TESYNC>
#define	AURORA_IRQ_READ_DONE		(0x0400)	// <RBDONE>
#define	AURORA_IRQ_V_SYNC			(0x0800)	// <VSY>
#define	AURORA_IRQ_H_SYNC			(0x1000)	// <HSY>
#define	AURORA_IRQ_V_BLANK			(0x2000)	// <VBL>
#define	AURORA_IRQ_H_BLANK			(0x4000)	// <HBL>
#define	AURORA_IRQ_RASTER			(0x8000)	// <RHIT>

// AURORA_MISC_STATUS
#define	AURORA_NO_END_WORD		(0x0001)	// <NTRM> AURORA_END を省く
#define	AURORA_BUSY_PE			(0x0008)	// <PBSY>
#define	AURORA_BUSY_TE			(0x0010)	// <TEBSY>
#define	AURORA_BUSY_SPRITE		(0x0020)	// <SBSY>
#define	AURORA_BUSY_MEMORY		(0x0040)	// <MBSY>
#define	AURORA_BUSY_RASTERIZER	(0x0080)	// <RZBSY>
#define	AURORA_MACRO_PENDING	(0x0100)	// <CMPND>
#define	AURORA_IN_V_SYNC		(0x0200)	// <VSY>
#define	AURORA_IN_V_BLANK		(0x0400)	// <VBL>
#define	AURORA_BUSY_CLEAR		(0x0800)	// <BCBSY>
#define	AURORA_BUSY_MACRO		(0x1000)	// <CMBSY>
#define	AURORA_SELECT			(0x8000)	// <SEL> HuC6261 の下位の口を、HuC6270（1番）から HuC6273 に切り替える。リセットのあとは 0

// AURORA_RESET
#define	AURORA_SOFT_RESET	(0x0001)	// <SRST> 列を空にする。レジスタは変わらない
#define	AURORA_HARD_RESET	(0x0002)	// <HRST>

// AURORA_H_TIMING、AURORA_V_TIMING の値。表示を始める所と、終わる所
#define	AURORA_TIMING(start, end)					(((end) << 7) | (start))
#define	AURORA_H_TIMING_256							AURORA_TIMING(61, 317)										// 256x240 のとき。NT_DOT_5MHZ と使う
#define	AURORA_V_TIMING_240							AURORA_TIMING(22, 262)

// AURORA_DISPLAY_CONTROL
#define	AURORA_DISPLAY_OFF							(0x1000)													// <VOD> 何も出さない（透明）
#define	AURORA_CLEAR_NONE							(0x0000)													// <BCM> 画面を切り替えたあとの、描くほうのバッファの消し方
#define	AURORA_CLEAR_COLOR							(0x0200)													// <BCM> AURORA_PE_CLEAR_COLOR と AURORA_PE_CLEAR_Z で埋める
#define	AURORA_CLEAR_TEXTURE						(0x0400)													// <BCM> テクスチャを写す
#define	AURORA_CLEAR_HIDDEN							(0x0080)													// <HCE> 埋める代わりに、描いていない所を透明とみなす
#define	AURORA_AUTO_SWAP							(0x0100)													// <ASWP>
#define	AURORA_SYNC_INTERVAL(count)					(count)														// <FSC> AURORA_IRQ_FRAME_SYNC を、何フレームごとに起こすか

// スプライト。表（SCT）をテクスチャのメモリに packed で置いて、2つのレジスタで動かす。番号の順に描くので、後ろほど手前
// 3D のコマンドとは別に動く。画面を切り替える前に、AURORA_IRQ_SPRITE_DONE を待つこと
//   aurora_write_reg(AURORA_SPRITE_ADDRESS, AURORA_SPRITE_TABLE(bank, first, count));
//   aurora_write_reg(AURORA_SPRITE_CONTROL, AURORA_SPRITE_START(first, count));
#define	AURORA_SPRITE_TABLE(bank, first, count)		((((count) & 0x700)) | ((bank) << 3) | ((first) >> 8))
#define	AURORA_SPRITE_START(first, count)			((((first) & 0xFF) << 8) | ((count) & 0xFF))

// 表の1個分は、16ワード
//   [0] 下の AURORA_SCT_* と、絵のバンク   [1] 下の AURORA_SCT_*（重なりと当たり判定）
//   [2] X   [3] Y   [4] 表示の大きさ（AURORA_SCT_SIZE）   [5] 絵の左上（AURORA_SCT_POS）   [6] 奥行き
//   ここから、回転と拡大のとき   [7] 絵の大きさ（AURORA_SCT_SIZE）
//   [8][9] 表示の左上が、絵のどこか（絵の左上からのドット数）   [10][11] 右へ1ドット進むと、絵の上を進む量（256 で1ドット）
#define	AURORA_SCT_WORDS							(16)
#define	AURORA_SCT_OFF								(0x0000)													// <Fnc.lvl 0> 描かない
#define	AURORA_SCT_NORMAL							(0x2000)													// <Fnc.lvl 1> そのまま描く
#define	AURORA_SCT_NORMAL_Z							(0x4000)													// <Fnc.lvl 2> 奥行きを使う
#define	AURORA_SCT_SCAN								(0x6000)													// <Fnc.lvl 3> 回転と拡大
#define	AURORA_SCT_TABLE							(0x8000)													// <Fnc.lvl 4> 1行ごとに変形
#define	AURORA_SCT_FLIP_X							(0x0100)													// [0]
#define	AURORA_SCT_FLIP_Y							(0x0200)													// [0]
#define	AURORA_SCT_COLLISION						(0x8000)													// [1] <CDen> 当たり判定をする
#define	AURORA_SCT_INVISIBLE						(0x4000)													// [1] <PDD> 色は描かない
#define	AURORA_SCT_Z_COMPARE						(0x2000)													// [1] <Zcmp>
#define	AURORA_SCT_Z_WRITE							(0x1000)													// [1] <ZWen>
#define	AURORA_SCT_FLAG_SET(flags)					((flags) << 4)												// [1] <Flag set bits> 描いた所に付ける印（0〜15）。AURORA_CLEAR_HIDDEN のときは、下の2ビットを 1 にする
#define	AURORA_SCT_SIZE(w, h)						((((h) - 1) << 8) | ((w) - 1))
#define	AURORA_SCT_POS(x, y)						(((y) << 8) | (x))

#endif	// __HUZ_AURORA_H__
