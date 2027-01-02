//--------------------------------------------------------------------------------------------------
// File		: file.h
// Desc		: huz-ace と imageconv のファイルを、チップに送る
//			: ファイルは、16 バイトの見出しのあとに、チップの形の中身が続く。なので、中身をそのまま送るだけでよい
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__FIGHT_FILE_H__
#define	__FIGHT_FILE_H__

// 見出し（16bit ずつ数えた場所）
#define	FILE_HEAD_COUNT		(2)				// .frm、.anm、.clpk の、目次の数
#define	FILE_HEAD_WORDS		(8)				// ここから中身

// build.sh が、ファイルから作る（data.c）
extern const unsigned short gStageKcg[];
extern const unsigned short gStageMap[];
extern const unsigned short gFrontKcg[];
extern const unsigned short gFrontMap[];
extern const unsigned short gFightClut[];
extern const unsigned short gEffectSsg[];
extern const unsigned short gEffectFrm[];
extern const unsigned short gEffectAnm[];
extern const unsigned short *const gSmilodonSsg[];		// 1枚に、4ポーズ
extern const unsigned short gSmilodonFrm[];
extern const unsigned short gSmilodonAnm[];
extern const unsigned short *const gMoaSsg[];
extern const unsigned short gMoaFrm[];
extern const unsigned short gMoaAnm[];
extern const unsigned char gHitPsg[];
extern const unsigned char gSwingPsg[];
extern const unsigned char gStartPsg[];

void filePictureToSup(const unsigned short *file, int chip, int address);
void filePictureToKing(const unsigned short *file, int address);
void fileMapToSup(const unsigned short *file, int chip, int address, int tile);
void fileMapToKing(const unsigned short *file, int address, int tile);
void fileClut(const unsigned short *file, int no);

#endif	// __FIGHT_FILE_H__
