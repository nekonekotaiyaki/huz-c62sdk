//--------------------------------------------------------------------------------------------------
// File		: page.h
// Desc		: 見本帳のページ
//			: 1ページが、1つの page_*.c。main.c の表に足すと、めくれるようになる
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__BG_PAGE_H__
#define	__BG_PAGE_H__

typedef struct _PAGE {
	const char *title;
	const char *guide;					// 操作の説明
	void (*init)(void);					// 絵を送って、KING の BG を決める
	void (*update)(void);				// 1画面に1回
} PAGE;

// page_sea.c
void seaInit(void);
void seaUpdate(void);

// page_board.c
void boardInit(void);
void boardUpdate(void);

// page_road.c
void roadInit(void);
void roadUpdate(void);

// page_torch.c
void torchInit(void);
void torchUpdate(void);

// page_water.c
void waterInit(void);
void waterUpdate(void);

#endif	// __BG_PAGE_H__
