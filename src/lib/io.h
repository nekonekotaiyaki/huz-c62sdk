//--------------------------------------------------------------------------------------------------
// File		: io.h
// Desc		: I/O のレジスタの読み書き。ライブラリの中だけで使う
//			: huzc の組み込み関数で、IO命令（in、out）になる。番地が定数なら、番地を作る命令も要らない
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_LIB_IO_H__
#define	__HUZ_LIB_IO_H__

#define	IN16(address)			__INPORTH(address)
#define	IN32(address)			__INPORTW(address)
#define	OUT8(address, data)		__OUTPORTB(address, data)
#define	OUT16(address, data)	__OUTPORTH(address, data)
#define	OUT32(address, data)	__OUTPORTW(address, data)

#endif	// __HUZ_LIB_IO_H__
