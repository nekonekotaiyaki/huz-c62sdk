//--------------------------------------------------------------------------------------------------
// File		: raster.h
// Desc		: 線ごとの書き換え。「この線から、このレジスタを、この値に」という表を作ると、割り込みが、その通りに書く
//			: 書くことのある線だけで割り込むので、少ないほど軽い
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_RASTER_H__
#define	__FIGHT_RASTER_H__

void rasterInit(void);
void rasterExit(void);

// 表を作る。線は 0〜239 で、上から順に足す。rasterEnd を呼ぶと、次の画面から使われる
void rasterBegin(void);
void rasterLine(int line);						// この線から
void rasterSet(int reg, int value);				// KING のレジスタ（KING_*）を、この値にする
void rasterSetNt(int reg, int value);			// HuC6261 のレジスタ（NT_*）を、この値にする
void rasterEnd(void);
int rasterCount(void);							// 今の表で、1画面に割り込む回数

void rasterFrame(void);							// 垂直帰線期間の割り込みから呼ぶ

#endif	// __FIGHT_RASTER_H__
