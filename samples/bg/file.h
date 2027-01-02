//--------------------------------------------------------------------------------------------------
// File		: file.h
// Desc		: huz-ace と imageconv のファイルを、チップに送る
//			: ファイルは、16 バイトの見出しのあとに、チップの形の中身が続く。なので、中身をそのまま送るだけでよい
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__BG_FILE_H__
#define	__BG_FILE_H__

// 見出し（16bit ずつ数えた場所）
#define	FILE_HEAD_COUNT		(2)				// .frm、.anm、.clpk の、目次の数
#define	FILE_HEAD_WORDS		(8)				// ここから中身

// build.sh が、ファイルから作る（data.c）
extern const unsigned short gSeaKcg[];
extern const unsigned short gSeaMap[];
extern const unsigned short gSeaClut[];
extern const unsigned short gPoleKcg[];
extern const unsigned short gPoleMap[];
extern const unsigned short gBoardKcg[];
extern const unsigned short gBoardClut[];
extern const unsigned short gRoadKcg[];
extern const unsigned short gRoadMap[];
extern const unsigned short gRoadClut[];
extern const unsigned short gTrainSsg[];
extern const unsigned short gSkyKcg[];
extern const unsigned short gSkyMap[];
extern const unsigned short gDungeonScg[];
extern const unsigned short gDungeonMap[];
extern const unsigned short gHeroSsg[];
extern const unsigned short gShadeKcg[];
extern const unsigned short gShadeMap[];
extern const unsigned short gTorchClut[];
extern const unsigned short gTownKcg[];
extern const unsigned short gTownMap[];
extern const unsigned short gFarKcg[];
extern const unsigned short gFarMap[];
extern const unsigned short gWaterScg[];
extern const unsigned short gWaterMap[];
extern const unsigned short gSwimSsg[];
extern const unsigned short gWaterClut[];

void filePictureToSup(const unsigned short *file, int chip, int address);
void filePictureToKing(const unsigned short *file, int address);
void fileMapToSup(const unsigned short *file, int chip, int address, int tile);
void fileMapToKing(const unsigned short *file, int address, int tile);
void fileClut(const unsigned short *file, int no);

#endif	// __BG_FILE_H__
