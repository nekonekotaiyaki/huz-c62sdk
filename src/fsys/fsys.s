;---------------------------------------------------------------------------------------------------
; File		: fsys.s
; Desc		: バックアップメモリのファイルのライブラリ（fsys.a）。中身は ROM の BIOS にあって、番号を入れて飛ぶだけ
; License	: zlib（全文は LICENSE）
;
; BIOS は、ファイルシステムの状態を、gp - 0x8000 からの 84 バイトに置く（gp 相対で届く範囲の、一番下）。その場所は、
; アプリの側（ここ）で用意する約束なので、BIOS を呼ぶ間だけ gp を差し替える。引数（ra0〜）と戻り値（rg0）は、そのまま受け渡しする
; 【CAUTION】呼んでいる間に割り込みが来ると、ハンドラには差し替えた gp が見える。ハンドラで near 変数を使わないこと
;---------------------------------------------------------------------------------------------------

BIOS			.equ	$FFF00008		; ROM の入口。rg0 に機能の番号を入れる
GP_OFFSET		.equ	$8000

;---------------------------------------------------------------------------------------------------
; 状態の置き場所（84 バイト）。始めは 0 でないといけないので、0 で埋まらない bss ではなく、初期値のあるデータにする
;---------------------------------------------------------------------------------------------------
		.seg	dseg
		.align	4
work:
		.dw	0,0,0,0,0,0,0
		.dw	0,0,0,0,0,0,0
		.dw	0,0,0,0,0,0,0

		.seg	cseg

fsys_init::
		mov	#0,rg0
		br	call_bios
fsys_mount::
		mov	#1,rg0
		br	call_bios
fsys_ctrl::
		mov	#2,rg0
		br	call_bios
fsys_getfsys::
		mov	#3,rg0
		br	call_bios
fsys_format::
		mov	#4,rg0
		br	call_bios
fsys_diskfree::
		mov	#5,rg0
		br	call_bios
fsys_getblocks::
		mov	#6,rg0
		br	call_bios
fsys_open::
		mov	#7,rg0
		br	call_bios
fsys_read::
		mov	#8,rg0
		br	call_bios
fsys_write::
		mov	#9,rg0
		br	call_bios
fsys_seek::
		mov	#10,rg0
		br	call_bios
fsys_htime::
		mov	#11,rg0
		br	call_bios
fsys_close::
		mov	#12,rg0
		br	call_bios
fsys_delete::
		mov	#13,rg0
		br	call_bios
fsys_rename::
		mov	#14,rg0
		br	call_bios
fsys_mkdir::
		mov	#15,rg0
		br	call_bios
fsys_rmdir::
		movea	#16,zero,rg0
		br	call_bios
fsys_chdir::
		movea	#17,zero,rg0
		br	call_bios
fsys_curdir::
		movea	#18,zero,rg0
		br	call_bios
fsys_ffiles::
		movea	#19,zero,rg0
		br	call_bios
fsys_nfiles::
		movea	#20,zero,rg0
		br	call_bios
fsys_efiles::
		movea	#21,zero,rg0
		br	call_bios
fsys_datetime::
		movea	#22,zero,rg0
		br	call_bios
fsys_m_init::
		movea	#23,zero,rg0
		br	call_bios
fsys_malloc::
		movea	#24,zero,rg0
		br	call_bios
fsys_free::
		movea	#25,zero,rg0
		br	call_bios
fsys_setblock::
		movea	#26,zero,rg0

call_bios:
		add	#-8,sp
		st.w	gp,0(sp)
		st.w	link,4(sp)
		mov	#work+GP_OFFSET,gp
		mov	#BIOS,rg2
		jal	jump_bios
		ld.w	0(sp),gp
		ld.w	4(sp),link
		add	#8,sp
		jmp	link
jump_bios:
		jmp	rg2
