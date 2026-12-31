;---------------------------------------------------------------------------------------------------
; File		: pio.s
; Desc		: PIO（ホストとの通信）のライブラリ（pio.a）。中身は ROM の BIOS にあって、番号を入れて飛ぶだけ
; License	: zlib（全文は LICENSE）
;
; 引数（ra0〜）と戻り値（rg0）は、そのまま BIOS と受け渡しする。BIOS から、直接アプリに戻る
;---------------------------------------------------------------------------------------------------

BIOS			.equ	$FFF00008		; ROM の入口
BIOS_PIO		.equ	$1B				; 分類（rg0）。機能の番号は rg1

		.seg	cseg

pio_sendchk::
		mov	#0,rg1
		br	call_bios
pio_recvchk::
		mov	#1,rg1
		br	call_bios
pio_fwrite::
		mov	#5,rg1
		br	call_bios
pio_fread::
		mov	#6,rg1
		br	call_bios
pio_fseek::
		mov	#7,rg1
		br	call_bios
pio_fopen::
		mov	#8,rg1
		br	call_bios
pio_fclose::
		mov	#9,rg1
		br	call_bios
pio_putchar::
		mov	#10,rg1
		br	call_bios
pio_putstr::
		mov	#11,rg1
		br	call_bios
pio_getchar::
		mov	#12,rg1
		br	call_bios
pio_recvbyte::
		mov	#13,rg1
		br	call_bios
pio_recvword::
		mov	#14,rg1
		br	call_bios
pio_sendbyte::
		mov	#15,rg1
		br	call_bios
pio_sendword::
		movea	#16,zero,rg1
		br	call_bios
pio_sendstrings::
		movea	#17,zero,rg1
		br	call_bios
pio_geterror::
		movea	#18,zero,rg1

call_bios:
		movea	#BIOS_PIO,zero,rg0
		mov	#BIOS,rg2
		jmp	rg2
