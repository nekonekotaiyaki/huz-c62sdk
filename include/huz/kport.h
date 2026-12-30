//--------------------------------------------------------------------------------------------------
// File		: kport.h
// Desc		: K-PORT（パッド、マウス、マルチタップをつなぐ口。2つある）
// port は、0 か 1。始める → 終わるのを待つ → 読む、の順に使う。読むまで、次は始められない
// 押した瞬間を調べることや、連射は、アプリの仕事
// 名前の後ろの < > は、マニュアルでの呼び名
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_KPORT_H__
#define	__HUZ_KPORT_H__

// 読み取りを始める。待たずに戻る
void kport_start(int port);

// 読み取りを始める。マルチタップを、最初の口に戻す。2つ目の口からは、kport_start を使う
void kport_start_first(int port);

// 終わったら 0 以外。割り込み（IRQ_KPORT）でも分かる
int kport_is_done(int port);

// 結果を読む。終わった印と、割り込みは、ここで消える
unsigned long kport_read(int port);

// つながっているもの
#define	KPORT_TYPE(data)	((int)((data) >> 28))				// <シグネチャ>
#define	KPORT_PAD			(15)
#define	KPORT_TAP			(14)
#define	KPORT_MOUSE			(13)

// パッドのボタン。押していると 1
#define	KPORT_PAD_1			(0x0001)							// <I>
#define	KPORT_PAD_2			(0x0002)							// <II>
#define	KPORT_PAD_3			(0x0004)							// <III>
#define	KPORT_PAD_4			(0x0008)							// <IV>
#define	KPORT_PAD_5			(0x0010)							// <V>
#define	KPORT_PAD_6			(0x0020)							// <VI>
#define	KPORT_PAD_SELECT	(0x0040)
#define	KPORT_PAD_RUN		(0x0080)
#define	KPORT_PAD_UP		(0x0100)
#define	KPORT_PAD_RIGHT		(0x0200)
#define	KPORT_PAD_DOWN		(0x0400)
#define	KPORT_PAD_LEFT		(0x0800)
#define	KPORT_PAD_MODE1		(0x1000)
#define	KPORT_PAD_MODE2		(0x4000)

// マウス。動いた量は、-127〜127
#define	KPORT_MOUSE_X(data)	((int)(signed char)((data) >> 8))
#define	KPORT_MOUSE_Y(data)	((int)(signed char)(data))
#define	KPORT_MOUSE_LEFT	(0x10000)							// <SW-L>
#define	KPORT_MOUSE_RIGHT	(0x20000)							// <SW-R>

#endif	// __HUZ_KPORT_H__
