//--------------------------------------------------------------------------------------------------
// File		: menu.c
// Desc		: 選ぶ画面の部品と、1フレーム進めるところ
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "draw.h"
#include "menu.h"
#include "pad.h"
#include "sound.h"
#include "text.h"

static void (*sDrawBack)(void);

//--------------------------------------------------------------------------------------------------
// menuSetBack
// Desc		: 後ろの絵を描く関数を登録する
// Param	: 関数。なければ 0
// Return	: なし
//--------------------------------------------------------------------------------------------------
void menuSetBack(void (*draw)(void))
{
	sDrawBack = draw;
}
//--------------------------------------------------------------------------------------------------
// menuFrame
// Desc		: 1フレーム進める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void menuFrame(void)
{
	if (sDrawBack != 0) {
		sDrawBack();
	}
	drawUpdate();
	padUpdate();
	soundUpdate();
}
//--------------------------------------------------------------------------------------------------
// menuChoose
// Desc		: 枠を出して、1つ選んでもらう
// Param	: X
//			: Y
//			: 幅
//			: 選ぶもの
//			: その数
//			: 始めに選んでおく番号
// Return	: 選んだ番号。II ボタンでやめたら -1
//--------------------------------------------------------------------------------------------------
int menuChoose(int x, int y, int w, const char *const *items, int count, int start)
{
	int cursor;
	int next;
	int pad;
	int i;

	textWindow(x, y, w, MENU_HEIGHT(count), TEXT_NORMAL);
	cursor = start;
	for (i = 0; i < count; i++) {
		textLine(x + 1, y + 1 + i * 2, w - 2, (i == cursor) ? TEXT_SELECT : TEXT_NORMAL, items[i]);
	}
	for (;;) {
		menuFrame();
		pad = padTrigger();
		next = cursor;
		if ((pad & KPORT_PAD_UP) != 0) {
			next = (cursor > 0) ? (cursor - 1) : (count - 1);
		}
		if ((pad & KPORT_PAD_DOWN) != 0) {
			next = (cursor < count - 1) ? (cursor + 1) : 0;
		}
		if (next != cursor) {
			soundPlay(SOUND_CURSOR);
			textLine(x + 1, y + 1 + cursor * 2, w - 2, TEXT_NORMAL, items[cursor]);
			textLine(x + 1, y + 1 + next * 2, w - 2, TEXT_SELECT, items[next]);
			cursor = next;
		}
		if ((pad & KPORT_PAD_1) != 0) {
			soundPlay(SOUND_DECIDE);
			return (cursor);
		}
		if ((pad & KPORT_PAD_2) != 0) {
			soundPlay(SOUND_CANCEL);
			return (-1);
		}
	}
}
