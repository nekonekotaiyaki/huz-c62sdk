//--------------------------------------------------------------------------------------------------
// File		: fsys.h
// Desc		: バックアップメモリのファイル。内蔵メモリ（/SRAM）と、カード（/CARD）
//			: 中身は ROM の BIOS にある。リンクするときに -lfsys を足す
// License	: zlib（全文は LICENSE）
//
// 名前と引数の順、構造体の並びは、本家のライブラリと同じ
//
// 使い方:
//   1. fsys_init に、作業用のメモリ（ヒープ）を渡す。ほかの関数は、そのあとで使う
//   2. ルートに、自分のゲームのディレクトリを1つ作って（fsys_mkdir）、ファイルはその中に作る。ルートには、ファイルを直接作らない
//      ディレクトリの名前は「18文字まで.メーカー ID」。フリーソフトの ID は FSW。例: "/SRAM/MYGAME.FSW"
//      その中に、さらにディレクトリを作らない（ROM の画面で整理できなくなる）
//   3. 書き終わったら、必ず fsys_close する
//
// パス: 区切りは '/'。終わりの 0 を含めて 128 バイトまで。大文字と小文字は、別の字として扱う
// 戻り値: 負の数は、下のエラー。割り込みの中では使わないこと
//--------------------------------------------------------------------------------------------------
#ifndef	__HUZ_FSYS_H__
#define	__HUZ_FSYS_H__

#define	FSYS_PATH_MAX		(128)			// パスの長さ。終わりの 0 を含む
#define	FSYS_FORMAT_ID		"FSYS_FORMAT_OK"	// fsys_format に渡す、間違って消さないための合言葉

// fsys_open のモード。O_CREAT、O_TRUNC、O_EXCL は、O_WRITE と一緒に使う
#define	O_READ				(0x0001)		// 読む
#define	O_WRITE				(0x0002)		// 書く
#define	O_APPEND			(0x0008)		// 開いたあと、終わりに動かす
#define	O_CREAT				(0x0200)		// なければ作る
#define	O_TRUNC				(0x0400)		// あれば、中身を捨てる
#define	O_EXCL				(0x0800)		// あれば、エラーにする

// fsys_seek の基準
#define	SEEK_SET			(0)				// 先頭
#define	SEEK_CUR			(1)				// 今の位置
#define	SEEK_END			(2)				// 終わり

// fsys_ctrl の番号。/SRAM と /CARD で使えるのは、CTRL_IPLREAD から下
#define	CTRL_VEC_RD			(0)
#define	CTRL_VEC_WT			(1)
#define	CTRL_NAME_RD		(2)
#define	CTRL_NAME_WT		(3)
#define	CTRL_OPT_JOB		(4)
#define	CTRL_IPLREAD		(5)				// 先頭の1レコードを読む
#define	CTRL_IPLWRITE		(6)				// 先頭の1レコードに書く。このあとは fsys_format が要る
#define	CTRL_BPBGET			(7)				// 媒体の形（BPB）を読む。初期化されていないと NOT_FMT が返るが、BPB には使える値が入る
#define	CTRL_BPBSET			(8)				// 媒体の形を書く。このあとは fsys_format が要る
#define	CTRL_GETSTAT		(9)				// 状態（FSYS_STAT_*）を返す

// CTRL_GETSTAT の戻り値のビット
#define	FSYS_STAT_BATTERY	(0x01)			// 電池がある
#define	FSYS_STAT_FORMAT	(0x02)			// 初期化してある
#define	FSYS_STAT_READY		(0x04)			// 使える
#define	FSYS_STAT_PROTECT	(0x08)			// 書けない

// ファイルの属性（FILESBF の atr）
#define	ATR_RDO				(0x01)			// 読むだけ
#define	ATR_HID				(0x02)			// 隠しファイル
#define	ATR_SYS				(0x04)			// システム
#define	ATR_VOL				(0x08)			// ボリューム名
#define	ATR_DIR				(0x10)			// ディレクトリ
#define	ATR_ARC				(0x20)			// ふつうのファイル

// エラーのときに呼ばれる関数（fsys_init）に渡される、何をしていたか
#define	IO_READ				(0)				// 読んでいた
#define	IO_WRITE			(1)				// 書いていた
#define	IO_CHECK			(2)				// 読む前、続けて書く前の確認
#define	IO_CTRL				(3)				// fsys_ctrl
#define	IO_WCHECK			(4)				// 最初に書く前の確認

// その関数の戻り値。ほかの負の数を返すと、エラーになる
#define	FSYS_TRAP_IGNORE	(0)				// 無視して続ける
#define	FSYS_TRAP_RETRY		(-1)			// もう一度やる

// エラー
#define	BAD_PARA			(-1)			// 引数がおかしい
#define	BAD_DRIVE			(-10)
#define	PATH_OVER			(-11)			// パスが長い
#define	NAME_OVER			(-12)			// 名前が長い
#define	EXT_OVER			(-13)			// 拡張子が長い
#define	BAD_DEVICE			(-14)
#define	NO_FILES			(-15)			// ファイルがない
#define	BAD_PATH			(-16)			// パスがおかしい
#define	BAD_NAME			(-17)			// 名前がおかしい
#define	MOUNTED				(-18)			// もう登録されている
#define	UMOUNTED			(-19)			// 登録されていない
#define	MOUNTBUSY			(-20)			// 使っているので、初期化できない
#define	FCB_EMPTY			(-21)
#define	HND_EMPTY			(-22)			// これ以上は開けない
#define	BAD_HND				(-23)			// ファイルの番号がおかしい
#define	BAD_MODE			(-24)			// 開いたモードでは、できない
#define	SEEK_OVER			(-25)			// ファイルの外へは動かせない
#define	FSYS_DIFF			(-26)
#define	CUR_DIR				(-27)			// カレントディレクトリなので、消せない
#define	BAD_CMD				(-28)			// 命令がおかしい。fsys_format の合言葉の間違いも、これ
#define	NOT_FMT				(-29)			// 初期化されていない
#define	NO_MEM				(-30)			// ヒープが足りない
#define	IO_BUSY				(-31)
#define	FILE_EXIST			(-32)			// 同じ名前がある
#define	BAD_FAT				(-33)			// 中身が壊れている
#define	DIR_FULL			(-34)			// ディレクトリがいっぱい
#define	DISK_FULL			(-35)			// 空きがない
#define	BAD_EXE				(-36)
#define	KEEP_PR				(-37)
#define	WRITE_PRO			(-38)			// 書けないようにしてある
#define	NOT_RDY				(-39)			// 用意ができていない。カードがないときなど
#define	SEC_NFND			(-40)			// セクターがない
#define	CRC_ERROR			(-41)
#define	OVER_RUN			(-42)

// 媒体ごとのドライバー。back から下は、ROM が使う
typedef struct fsys {
	unsigned char	name[16];				// 名前。/SRAM なら "/DOS/SRAM"
	int				(*dev_call)();
	void			*dev_type;				// 標準の2つでは DPB
	int				access_f;				// 使っている数
	struct fsys		*back;
	struct fsys		*next;
	int				path_len;
	unsigned char	path[FSYS_PATH_MAX];
} FSYS;

// ファイルを探すときの状態と、見つかったもの
typedef struct filesbf {
	int				fsys_flg;				// ここから temp までは、ROM が使う
	FSYS			*fsysp;
	unsigned char	temp[64];
	int				fsize;					// 大きさ
	int				ftime;					// 日時（FSYS_TIME の形）
	int				atr;					// 属性（ATR_*）
	unsigned char	path[FSYS_PATH_MAX];
	unsigned char	*name;					// 見つかった名前
	unsigned char	*upath;
	int				name_max;
} FILESBF;

// 媒体の様子。エラーのときに呼ばれる関数に渡される
typedef struct dpb {
	int				dev_id;
	int				rec_offset;
	int				rec_sft;
	int				sft_byt;
	int				(*dev_call)();
	unsigned short	ej_flg;					// 1 なら、取り出せる
	unsigned short	secsiz;					// 1セクターのバイト数
	unsigned char	secsft;					// それが 2 の何乗か
	unsigned char	clsiz;					// 1クラスターのセクター数
	unsigned char	clsft;					// それが 2 の何乗か
	unsigned char	mid;					// 媒体の種類
	unsigned int	fattop;					// FAT の先頭のセクター
	unsigned char	nfat;					// FAT の数
	unsigned char	fatlen;					// FAT 1つのセクター数
	unsigned short	fat_max;				// クラスターの番号の最大 + 1
	unsigned int	dirtop;					// ルートディレクトリの先頭のセクター
	unsigned short	dircnt;					// 1セクターに入る項目の数
	unsigned short	dirlen;					// ルートディレクトリのセクター数
	unsigned int	datatop;				// データの先頭のセクター
	int				free_fat;				// 空いているクラスターの数。-1 なら、まだ数えていない
	unsigned short	new_fat;				// 最後に割り当てたクラスター
	unsigned short	def_fat;				// カレントディレクトリのクラスター。ルートは 0
	unsigned char	def_dir[64];			// カレントディレクトリの名前
} DPB;

// 媒体の形（BIOS パラメータ）。CTRL_BPBGET と CTRL_BPBSET で使う
typedef struct bpb {
	unsigned short	secsiz;					// 1セクターのバイト数
	unsigned char	clsiz;					// 1クラスターのセクター数
	unsigned char	nfat;					// FAT の数
	unsigned short	nrsvsect;				// 先頭の、使わないセクター数
	unsigned short	dirents;				// ルートディレクトリの項目の数
	unsigned short	maxsect;				// 全セクター数。0 なら bigsect を使う
	unsigned char	mid;					// 媒体の種類
	unsigned char	fatlen;					// FAT 1つのセクター数
	unsigned int	bigsect;
	unsigned short	nsect;					// 1トラックのセクター数
	unsigned short	nheads;					// ヘッドの数
	unsigned int	nhs;
} BPB;

// 日時。fsys_htime と fsys_datetime で使う。2044年からは、int では負の数になる
#define	FSYS_TIME(year, month, day, hour, minute, second)	\
	((((year) - 1980) << 25) | ((month) << 21) | ((day) << 16) | ((hour) << 11) | ((minute) << 5) | ((second) >> 1))

// 始める。sptr から eptr の手前までを、ヒープに使う。err_trap は、エラーのときに呼ばれる関数で、要らなければ 0
//   int err_trap(int function, DPB *dpb, int error);		// function は IO_*、戻り値は FSYS_TRAP_*
int fsys_init(unsigned char *sptr, unsigned char *eptr, int (*err_trap)());

// 媒体
int fsys_format(const unsigned char *path, const unsigned char *fmt_id);	// 中身が全部消える。fmt_id は FSYS_FORMAT_ID。path に、ボリューム名を続けてもよい
int fsys_diskfree(const unsigned char *path);								// 空きのバイト数
int fsys_getblocks(const unsigned char *path);								// 場所を取る単位（バイト数）。1バイトのファイルでも、これだけ使う
int fsys_ctrl(const unsigned char *path, int no, unsigned char *buf, int len);	// no は CTRL_*
FSYS *fsys_getfsys(const unsigned char *path);								// なければ 0
int fsys_mount(const unsigned char *path, FSYS *fsys);						// ドライバーを足す。ふつうのゲームでは使わない

// ファイル
int fsys_open(const unsigned char *path, int mode);							// mode は O_*。0 以上のファイルの番号を返す
int fsys_read(int hnd, unsigned char *bf, int length);						// 読んだ長さを返す。終わりなら 0
int fsys_write(int hnd, const unsigned char *bf, int length);				// 書いた長さを返す。length が 0 なら、今の位置から後ろを切り捨てる
int fsys_seek(int hnd, int offset, int mode);								// mode は SEEK_*。動かしたあとの、先頭からの位置を返す
int fsys_htime(int hnd, int time);											// 日時を決める。書くときは fsys_close の直前に。-1 なら、今の日時を返す
int fsys_close(int hnd);
int fsys_delete(const unsigned char *path);
int fsys_rename(const unsigned char *old_path, const unsigned char *new_name);	// new_name は名前だけ。ディレクトリは付けない

// ディレクトリ
int fsys_mkdir(const unsigned char *path);
int fsys_rmdir(const unsigned char *path);									// 中が空のものだけ
int fsys_chdir(const unsigned char *path);
int fsys_curdir(unsigned char *buff);										// buff は FSYS_PATH_MAX バイト

// 探す。path には '*' と '?' が使える。fsys_ffiles で始めて、0 が返る間、fsys_nfiles で次を探す。見つからなくなると NO_FILES
// 終わったら、必ず fsys_efiles を呼ぶ。呼ばないと、使っている途中とみなされて、初期化（fsys_format）ができない
int fsys_ffiles(FILESBF *bf, const unsigned char *path);
int fsys_nfiles(FILESBF *bf);
int fsys_efiles(FILESBF *bf);

// 内部の日時。このあとに作るファイルやディレクトリの日時になる。始めは「日付なし」なので、発売日などを入れておく
// 前の日時を返す。-1 なら、変えずに、今の日時を返す
unsigned int fsys_datetime(unsigned int time);

// fsys_init に渡したヒープから、メモリをもらう
int fsys_m_init(unsigned char *sptr, unsigned char *eptr);
void *fsys_malloc(int len);													// 足りなければ 0
int fsys_free(void *mp);
int fsys_setblock(char *mp, int new_len);									// 大きさを変える

#endif	// __HUZ_FSYS_H__
