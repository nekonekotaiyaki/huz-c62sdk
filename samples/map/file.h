//--------------------------------------------------------------------------------------------------
// File		: file.h
// Desc		: huz-ace と imageconv のファイルを、チップに送る
//			: ファイルは、16 バイトの見出しのあとに、チップの形の中身が続く。なので、中身をそのまま送るだけでよい
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#ifndef	__MAP_FILE_H__
#define	__MAP_FILE_H__

// build.sh が、ファイルから作る（data.c）
extern const unsigned short gTownScg[];
extern const unsigned short gTownMap[];
extern const unsigned short gTownClut[];
extern const unsigned short gLocoSsg[];
extern const unsigned short gTextKcg[];
extern const unsigned short gTextMap[];

void filePictureToSup(const unsigned short *file, int chip, int address);
void filePictureToKing(const unsigned short *file, int address);
void fileMapToSup(const unsigned short *file, int chip, int address, int tile);
void fileMapToKing(const unsigned short *file, int address, int tile);
void fileClut(const unsigned short *file, int no);

#endif	// __MAP_FILE_H__
