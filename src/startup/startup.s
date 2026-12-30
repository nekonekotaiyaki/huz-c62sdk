;---------------------------------------------------------------------------------------------------
; File		: startup.s
; Desc		: ゲーム用の起動コード（_startup.o）。リンクの入力の先頭に置く（0x8000 から実行されるため）
; License	: zlib（全文は LICENSE）
;
; SDK の _startup.o の代わりに使う。外から見える約束（公開シンボル、レジスタの初期値、終わり方）は合わせて、
; コードは独自に書いたもの。
;   公開するもの  __start  入り口
;                 exit     プログラムを終わる。main から戻ったときも、ここへ来る
;   使うもの      main、_stk_top（stack.s）、_Sgdseg（リンカーが作る）
;
; 【SDK の _startup.o と違うところ】
;   - 警告文を出さない。10秒待たない。画面（HuC6270、HuC6261）には触らない。使う前に、アプリが初期化すること
;   - 命令キャッシュを有効にしてから main を呼ぶ（SDK のものは、消すだけで、無効のまま。有効にするのは、
;     アプリが VLIB の cache_enable() を呼んだとき）。プログラムを書き換えながら動くアプリは、自分でキャッシュを消すこと
;   - 割り込みの禁止を、最初に行う
; 【CAUTION】
;   - bseg は 0 で埋めない（SDK のものと同じ）。初期値のない変数の中身は、決まっていない
;   - 割り込みマスク（IMR）は、SDK のものと同じで、全部許可（0）にする。CPU の側で禁止しているので、割り込みは来ない。
;     アプリが割り込みを許可する前に、ハンドラの登録と、IMR の設定をすること
;   - 終わったあとに飛ぶ 0x7FE4（ROM の割り込みベクタの表の9番目）は、SDK のものと同じ。実機の ROM の動きは分からない
;---------------------------------------------------------------------------------------------------

PSW_ID			.equ	$1000			; 割り込み禁止
PSW_KEEP		.equ	$3FFF			; NP（ビット15）と EP（ビット14）を 0 にする
CHCW_CLEAR		.equ	$10001			; 命令キャッシュを消す（先頭から 0x100 エントリ）
CHCW_ENABLE		.equ	2				; 命令キャッシュを使う

PSG_CHSEL		.equ	$100			; HuC6230 PSG チャンネル選択
PSG_MAL			.equ	$102			; HuC6230 PSG メインアンプレベル
PSG_AL			.equ	$108			; HuC6230 PSG チャンネルアンプレベル（0 で停止）
PSG_CH_MAX		.equ	5

ITC_IMR			.equ	$E40			; 割り込みマスク（1 で禁止）
ITC_ILR0		.equ	$E80			; 割り込みレベル（3ビットずつ、下から HuC6273、6270-B、6272、6270-A）
ITC_ILR1		.equ	$EC0			; 割り込みレベル（3ビットずつ、下から K-PORT、拡張バス、タイマー）
ITC_ILR0_INIT	.equ	7|6<<3|5<<6|4<<9	; リセットしたときと同じ
ITC_ILR1_INIT	.equ	3|2<<3|1<<6

AUR_MSTAT		.equ	$500028			; HuC6273 MSTAT
AUR_MSTAT_KEEP	.equ	$7FFF			; VDP Select（ビット15）を 0 にする

ROM_EXIT		.equ	$7FE4			; プログラムが終わったときに飛ぶ所

		.globl	main
		.globl	_stk_top
		.globl	_Sgdseg

;---------------------------------------------------------------------------------------------------
; near 変数がないプログラムでも、gdseg を必ず作る（リンカーは、セグメントがないと _Sgdseg を作らないため）
;---------------------------------------------------------------------------------------------------
		.seg	gdseg
		.dw		0

		.seg	cseg

;---------------------------------------------------------------------------------------------------
; 入り口
;---------------------------------------------------------------------------------------------------
__start::
		mov	#_stk_top,sp
		mov	#_Sgdseg,gp
		jal	quiet

		ldsr	zero,chcw
		mov	#CHCW_CLEAR,rg0
		ldsr	rg0,chcw
		mov	#CHCW_ENABLE,rg0
		ldsr	rg0,chcw

		jal	main

;---------------------------------------------------------------------------------------------------
; 終わり。関数の深いところから呼ばれることもあるので、sp を戻す
;---------------------------------------------------------------------------------------------------
exit::
		mov	#_stk_top,sp
		jal	quiet
		movea	#ROM_EXIT,zero,rg0
		jmp	rg0

;---------------------------------------------------------------------------------------------------
; 割り込みを止めて、割り込みコントローラと、PSG、HuC6273 の表示の選択を、決まった状態にする
; 壊すレジスタ: rg0、rg1
;---------------------------------------------------------------------------------------------------
quiet:
		stsr	psw,rg0
		andi	#PSW_KEEP,rg0,rg0
		ori	#PSW_ID,rg0,rg0
		ldsr	rg0,psw

		out.h	zero,ITC_IMR(zero)
		movea	#ITC_ILR0_INIT,zero,rg0
		out.h	rg0,ITC_ILR0(zero)
		movea	#ITC_ILR1_INIT,zero,rg0
		out.h	rg0,ITC_ILR1(zero)

		out.h	zero,PSG_MAL(zero)
		mov	#PSG_CH_MAX,rg0
quiet_loop:
		out.h	rg0,PSG_CHSEL(zero)
		out.h	zero,PSG_AL(zero)
		add	#-1,rg0
		bge	quiet_loop

		movhi	#hi1(AUR_MSTAT),zero,rg1
		in.h	lo(AUR_MSTAT)(rg1),rg0
		andi	#AUR_MSTAT_KEEP,rg0,rg0
		out.h	rg0,lo(AUR_MSTAT)(rg1)
		jmp	link
