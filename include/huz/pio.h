//--------------------------------------------------------------------------------------------------
// File		: pio.h
// Desc		: PIO。ホスト（PC）との通信。文字の表示と、ホストのファイル
//			: 中身は ROM の BIOS にある。リンクするときに -lpio を足す
// License	: zlib（全文は LICENSE）
//
// 名前と引数の順は、本家のライブラリと同じ。ホストが相手をしていないと（デバッガが動いていないなど）、返事を待って止まる
// 1回のやり取りは、終わるまで戻らない。割り込みの中では使わないこと
// 【CAUTION】Huz の ROM には、まだ中身がなく、0 を返すだけのものがある。「Huz の ROM では 0」と書いた
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_PIO_H__
#define	__HUZ_PIO_H__

// pio_fseek の基準
#define	PIO_SEEK_SET		(0)			// ファイルの先頭
#define	PIO_SEEK_CUR		(1)			// 今の位置
#define	PIO_SEEK_END		(2)			// ファイルの終わり

// ホストの画面への表示。改行は "\r\n"
void pio_putchar(int c);
void pio_putstr(const char *str);

// ホストのキーボードから1文字。押されるまで待つ
int pio_getchar(void);													// Huz の ROM では 0

// ホストのファイル。len は 1 以上にすること。失敗すると、負の数を返す
int pio_fopen(const char *file, const char *mode);						// mode は "r"、"w"、"a"、"r+"、"w+"、"a+"。戻り値はファイル番号
void pio_fclose(int fh);
int pio_fread(int fh, int len, void *buf);								// 読んだ長さを返す。終わりに着くと、len より短い。buf は len の分だけ書き換わる
int pio_fwrite(int fh, int len, const void *buf);						// 書いた長さを返す
int pio_fseek(int fh, int pos, int from_where);							// from_where は PIO_SEEK_*。動かしたあとの、先頭からの位置を返す
int pio_geterror(void);													// ホストで最後に起きたエラーの番号（MS-DOS の番号）

// 通信の状態
int pio_sendchk(void);													// 0 なら送れる。Huz の ROM では 0
int pio_recvchk(void);													// 0 以外なら、ホストからデータが来ている。Huz の ROM では 0

// 生のデータのやり取り。相手のプログラムと、送る順を決めて使う
unsigned char pio_recvbyte(void);										// Huz の ROM では 0
unsigned int pio_recvword(void);										// Huz の ROM では 0
void pio_sendbyte(unsigned char data);									// Huz の ROM では、何もしない
void pio_sendword(unsigned int data);									// Huz の ROM では、何もしない
void pio_sendstrings(const char *str);									// Huz の ROM では、何もしない

#endif	// __HUZ_PIO_H__
