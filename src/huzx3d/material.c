//--------------------------------------------------------------------------------------------------
// File		: material.c
// Desc		: 材質。テクスチャと、色
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include <huz/nt.h>
#include "x3d.h"

// 見出し（16bit ずつ数えた場所）
#define	APIC_WIDTH			(2)
#define	APIC_HEIGHT			(3)
#define	APIC_MODE			(4)				// 明るさと色の分け方（下の8ビット）
#define	CLPK_COUNT			(2)				// 目次の数

#define	TEXEL(line)			((line) * 256 * 2)	// unpacked のアドレス

// 明るさと色の分け方。並びは .apic の番号と同じ
static const unsigned short sModes[] = { AURORA_PE_I6C3, AURORA_PE_I5C4, AURORA_PE_I4C5, AURORA_PE_I3C6 };

static void LoadColors(const unsigned short *clpk);

//--------------------------------------------------------------------------------------------------
// LoadColors
// Desc		: .clpk の色を、パレットに送る。送り先の番号は、huz-AME で決めてある
// Param	: ファイル。0 なら何もしない
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void LoadColors(const unsigned short *clpk)
{
	const unsigned short *entry;
	const unsigned short *colors;
	int i;

	if (clpk == 0) {
		return;
	}
	// 目次（送り先の番号、色の数）のあとに、色が、目次の順に続いている
	entry = clpk + FILE_HEAD_WORDS;
	colors = entry + clpk[CLPK_COUNT] * 2;
	for (i = 0; i < clpk[CLPK_COUNT]; i++) {
		nt_write_palette(entry[0], colors, entry[1]);
		colors += entry[1];
		entry += 2;
	}
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetColorMode
// Desc		: 色の番号の、明るさと色の分け方を決める。画面全体で1つ。材質を作る前に呼ぶ
// Param	: AURORA_PE_I6C3、I5C4、I4C5、I3C6
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetColorMode(int mode)
{
	unsigned short command[2];
	int i;

	huzx3dWait();
	command[0] = AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_IC_MASK, 1);
	command[1] = mode;
	huzx3dSend(command, 2);
	gHuzx3d.mode = mode;

	// 1 が続いている下のほうが色、0 をはさんで、上のほうが明るさ
	for (i = 0; (mode & (1 << i)) != 0; i++) {
		;
	}
	gHuzx3d.colorMax = mode & 0x0FFF & ~((1 << i) - 1);
}
//--------------------------------------------------------------------------------------------------
// huzx3dCreateMaterial
// Desc		: 絵のある材質を作る。絵を、テクスチャのメモリに置く
// Param	: .apic
//			: .clpk（0 なら、パレットは変えない）
// Return	: 材質。分け方が違うか、空きがなければ 0
//--------------------------------------------------------------------------------------------------
HUZX3DMATERIAL *huzx3dCreateMaterial(const unsigned short *apic, const unsigned short *clpk)
{
	HUZX3DMATERIAL *material;
	int width;
	int height;
	int i;

	width = apic[APIC_WIDTH];
	height = apic[APIC_HEIGHT];
	i = apic[APIC_MODE] & 0xFF;
	if ((i >= WORDS(sModes)) || (sModes[i] != gHuzx3d.mode) || (height > BANK_LINES) || (width > BANK_LINES)) {
		return (0);
	}
	// 低い絵は、1つのバンクに縦に詰める
	if ((gHuzx3d.pictureBank < 0) || (gHuzx3d.pictureLine + height > BANK_LINES)) {
		if (gHuzx3d.bankNext >= BANK_COUNT) {
			return (0);
		}
		gHuzx3d.pictureBank = gHuzx3d.bankNext++;
		gHuzx3d.pictureLine = 0;
	}
	material = (HUZX3DMATERIAL *)huzx3dAlloc(sizeof(HUZX3DMATERIAL));
	if (material == 0) {
		return (0);
	}
	material->bank = gHuzx3d.pictureBank;
	material->offset = gHuzx3d.pictureLine;
	material->color = gHuzx3d.colorMax;
	gHuzx3d.pictureLine += height;

	huzx3dWait();
	for (i = 0; i < height; i++) {
		aurora_write_texture_unpacked(material->bank, TEXEL(material->offset + i), apic + FILE_HEAD_WORDS + i * width, width);
	}
	LoadColors(clpk);
	return (material);
}
//--------------------------------------------------------------------------------------------------
// huzx3dCreateColorMaterial
// Desc		: 絵のない材質を作る
// Param	: 色の番号（C）
//			: .clpk（0 なら、パレットは変えない）
// Return	: 材質。ヒープが足りなければ 0
//--------------------------------------------------------------------------------------------------
HUZX3DMATERIAL *huzx3dCreateColorMaterial(int color, const unsigned short *clpk)
{
	HUZX3DMATERIAL *material;

	material = (HUZX3DMATERIAL *)huzx3dAlloc(sizeof(HUZX3DMATERIAL));
	if (material != 0) {
		material->color = gHuzx3d.colorMax | color;
		LoadColors(clpk);
	}
	return (material);
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetMaterialHoles
// Desc		: 網目にして、下を透かす
// Param	: 材質
//			: 4x4 ドットのうち、描かない所のビット。0 なら網目なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetMaterialHoles(HUZX3DMATERIAL *material, int holes)
{
	material->holes = holes;
}
//--------------------------------------------------------------------------------------------------
// huzx3dSetMaterialTwoSided
// Desc		: 裏向きの面も描くかどうかを決める
// Param	: 材質
//			: 0 以外なら、裏向きの面も描く
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSetMaterialTwoSided(HUZX3DMATERIAL *material, int isTwoSided)
{
	material->isTwoSided = (isTwoSided != 0);
}
