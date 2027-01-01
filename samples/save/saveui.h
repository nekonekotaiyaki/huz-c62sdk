//--------------------------------------------------------------------------------------------------
// File		: saveui.h
// Desc		: セーブとロードの画面。本体かカードかを選んで、セーブ、ロード、コピー、削除、カードの初期化ができる
//			: 保存するものの中身は知らない。一覧に出す字は、ゲームの側の関数（label）で作る
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__SAVE_SAVEUI_H__
#define	__SAVE_SAVEUI_H__

#define	SAVEUI_SAVE			(0)
#define	SAVEUI_LOAD			(1)

// 画面を出す。セーブかロードができたら 0 以外、やめたら 0 を返す。画面は消してから戻る
//   mode   SAVEUI_*
//   data   セーブするもの。ロードできたときは、ここに入る
//   size   そのバイト数。SAVE_DATA_MAX（save.h）まで
//   label  一覧に出す字を作る関数。text に、TEXT_SIZE - 8 バイトまで
int saveuiOpen(int mode, void *data, int size, void (*label)(char *text, const void *data));

#endif	// __SAVE_SAVEUI_H__
