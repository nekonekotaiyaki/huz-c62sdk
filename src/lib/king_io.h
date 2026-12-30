//--------------------------------------------------------------------------------------------------
// File		: king_io.h
// Desc		: HuC6272（KING）の口。king.c と king_scsi.c で使う
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_LIB_KING_IO_H__
#define	__HUZ_LIB_KING_IO_H__

#include "io.h"

#define	KING_AR				(0x600)		// 書くと番号
#define	KING_STATUS			(0x600)		// 読むとステータス
#define	KING_DR				(0x604)

#endif	// __HUZ_LIB_KING_IO_H__
