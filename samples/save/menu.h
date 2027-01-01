//--------------------------------------------------------------------------------------------------
// File		: menu.h
// Desc		: 選ぶ画面の部品と、1フレーム進めるところ
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__SAVE_MENU_H__
#define	__SAVE_MENU_H__

// 1フレーム進める。画面に出して、パッドを読んで、音を進める
// 選んでいる間も、後ろの猫が消えないように、menuSetBack で登録した関数を毎フレーム呼ぶ
void menuSetBack(void (*draw)(void));
void menuFrame(void);

// 枠を出して、1つ選んでもらう。座標と大きさは、タイルの数。枠は、出したままにする
// 選んだ番号を返す。II ボタンでやめたら -1
int menuChoose(int x, int y, int w, const char *const *items, int count, int start);
#define	MENU_HEIGHT(count)	((count) * 2 + 2)		// 枠の高さ

#endif	// __SAVE_MENU_H__
