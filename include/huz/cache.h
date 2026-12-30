//--------------------------------------------------------------------------------------------------
// File		: cache.h
// Desc		: CPU の命令キャッシュ
// 起動コード（_startup.o）が、有効にしてから main を呼ぶ。プログラムを書き換えたときは、cache_clear で消す
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_CACHE_H__
#define	__HUZ_CACHE_H__

void cache_enable(void);
void cache_disable(void);
void cache_clear(void);

#endif	// __HUZ_CACHE_H__
