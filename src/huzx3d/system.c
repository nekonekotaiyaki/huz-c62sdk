//--------------------------------------------------------------------------------------------------
// File		: system.c
// Desc		: 始めと終わり、ヒープ、コマンドの送り方
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "x3d.h"

#define	ALIGN				(4)

X3D gHuzx3d;

static const unsigned short sSetup[] = {
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_MASK, 1), 0xFFFF,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_TARGET, 1), AURORA_PE_WRITE_COLOR | AURORA_PE_WRITE_Z,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CONTROL, 1), PE_CONTROL,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CLEAR_COLOR, 1), 0,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CLEAR_MASK, 1), 0xFFFF,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CLEAR_Z, 1), 0,			// 一番奥
	AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_CONTROL, 1),
		AURORA_TE_IC_MODE | AURORA_TE_LIGHT_ON | AURORA_TE_SPECULAR_ON | AURORA_TE_CULL_BACK | AURORA_TE_MESH_OFF,
	AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_CLIP, 4), 0, 0, 255, 239,
	AURORA_COMMAND(AURORA_CMD_WRITE_TE | AURORA_TE_WINDOW, 4), 128, 128, -128, 120,
};

// ここまでの 3D を描き終わったら、画面を切り替える。終わったら知らせる（AURORA_IRQ_PE_SYNC）
// 切り替えと消去が終わるまで待たされるのは、次に FRAME_CONTROL を書くとき。だから、何もしない FRAME_CONTROL を
// 1つ挟んでから、知らせを頼む <Appendix A>
static const unsigned short sFlip[] = {
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_FRAME_CONTROL, 1),
		AURORA_PE_SWAP | AURORA_PE_SHOW_OTHER | AURORA_PE_SWAP_VBLANK,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_FRAME_CONTROL, 1),
		0,
	AURORA_COMMAND(AURORA_CMD_WRITE_PE | AURORA_PE_CONTROL, 1),
		PE_CONTROL | AURORA_PE_SYNC,
};

static void WaitIrq(int mask);

//--------------------------------------------------------------------------------------------------
// WaitIrq
// Desc		: HuC6273 の印が立つのを待って、消す。描いている途中なら、待つ間に、またがる三角形の計算を進める
// Param	: AURORA_IRQ_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void WaitIrq(int mask)
{
	while ((aurora_read_reg(AURORA_IRQ_STATUS) & mask) == 0) {
		if (gHuzx3d.isWorking) {
			gHuzx3d.isWorking = huzx3dWorkJoint();
		}
	}
	if (mask == AURORA_IRQ_PE_SYNC) {
		gHuzx3d.flipCount++;				// 印を消す前に数える。割り込みの中からは、いつでも、どちらかで分かる
	}
	aurora_write_reg(AURORA_IRQ_CLEAR, mask);
}
//--------------------------------------------------------------------------------------------------
// huzx3dAlloc
// Desc		: ヒープからもらう。中身は 0 にする
// Param	: バイト数
// Return	: 場所。足りなければ 0
//--------------------------------------------------------------------------------------------------
void *huzx3dAlloc(int size)
{
	int *result;
	int *p;

	size = (size + ALIGN - 1) & ~(ALIGN - 1);
	if (size > gHuzx3d.heapEnd - gHuzx3d.heap) {
		return (0);
	}
	result = (int *)gHuzx3d.heap;
	gHuzx3d.heap += size;
	for (p = result; (char *)p < gHuzx3d.heap; p++) {
		*p = 0;
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// huzx3dGetHeapFree
// Desc		: ヒープの残りを調べる
// Param	: なし
// Return	: バイト数
//--------------------------------------------------------------------------------------------------
int huzx3dGetHeapFree(void)
{
	return (gHuzx3d.heapEnd - gHuzx3d.heap);
}
//--------------------------------------------------------------------------------------------------
// huzx3dSend
// Desc		: コマンドを送る。動いているコマンドの列が終わるまで、次のコマンドは送れないので、待つ
// Param	: コマンド
//			: ワード数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dSend(const unsigned short *command, int words)
{
	if (gHuzx3d.isFlipping) {
		WaitIrq(AURORA_IRQ_PE_SYNC);
		aurora_write_reg(AURORA_IRQ_CLEAR, AURORA_IRQ_MACRO_DONE);	// 切り替えの列も、その前の列も、もう終わっている
		gHuzx3d.isFlipping = 0;
		gHuzx3d.isDrawing = 0;
	}
	if (gHuzx3d.isDrawing) {
		WaitIrq(AURORA_IRQ_MACRO_DONE);
		gHuzx3d.isDrawing = 0;
	}
	if (words > 0) {
		aurora_send_command(command, words);
	}
}
//--------------------------------------------------------------------------------------------------
// huzx3dGetFlipCount
// Desc		: 画面が切り替わったのを確かめた回数を返す。割り込みの中で呼んでもよい
// Param	: なし
// Return	: 回数
//--------------------------------------------------------------------------------------------------
int huzx3dGetFlipCount(void)
{
	return (gHuzx3d.flipCount);
}
//--------------------------------------------------------------------------------------------------
// huzx3dWait
// Desc		: 頼んだものが、全部終わるのを待つ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dWait(void)
{
	huzx3dSend(0, 0);
}
//--------------------------------------------------------------------------------------------------
// huzx3dInit
// Desc		: HuC6273 を使えるようにする。HuC6261 につないで、下位の HuC6270 と入れ替える
// Param	: ヒープ（4バイトの境目から）
//			: ヒープのバイト数
// Return	: 0=成功
//			: 負の数=ヒープが小さい
//--------------------------------------------------------------------------------------------------
int huzx3dInit(void *heap, int size)
{
	int i;

	if (size < ALIGN) {
		return (-1);
	}
	gHuzx3d.heapTop = (char *)heap;
	gHuzx3d.heapEnd = gHuzx3d.heapTop + (size & ~(ALIGN - 1));
	gHuzx3d.isDrawing = 0;
	gHuzx3d.isFlipping = 0;
	gHuzx3d.isWorking = 0;

	aurora_write_reg(AURORA_RESET, AURORA_HARD_RESET);
	aurora_write_reg(AURORA_IRQ_MASK, 0);
	aurora_write_reg(AURORA_IRQ_CLEAR, 0xFFFF);
	aurora_write_reg(AURORA_MISC_STATUS, AURORA_SELECT | AURORA_NO_END_WORD);
	// バッファを埋める代わりに、描いていない所を透明とみなす。埋める時間（1フレームの3分の1くらい）が要らない
	aurora_write_reg(AURORA_DISPLAY_CONTROL, AURORA_CLEAR_NONE | AURORA_CLEAR_HIDDEN);
	aurora_write_reg(AURORA_H_TIMING, AURORA_H_TIMING_256);
	aurora_write_reg(AURORA_V_TIMING, AURORA_V_TIMING_240);
	huzx3dSend(sSetup, WORDS(sSetup));
	huzx3dDefaults();
	huzx3dReset();
	for (i = 0; i < 2; i++) {				// 2枚のバッファを、両方とも消しておく
		huzx3dPresent();
		huzx3dWait();
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// huzx3dReset
// Desc		: 作ったものを全部捨てる。カメラや光、明るさと色の分け方は、そのまま
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dReset(void)
{
	huzx3dWait();
	gHuzx3d.heap = gHuzx3d.heapTop;
	gHuzx3d.meshes = 0;
	gHuzx3d.bankNext = 0;
	gHuzx3d.pictureBank = -1;
	gHuzx3d.commandBank = -1;
	gHuzx3d.orderCount = 0;

	// 画面を切り替えるコマンドは、いつも置いておく
	gHuzx3d.flipWords = WORDS(sFlip);
	huzx3dAllocCommand(gHuzx3d.flipWords, &gHuzx3d.flipBank, &gHuzx3d.flipAddress);
	aurora_write_texture_packed(gHuzx3d.flipBank, gHuzx3d.flipAddress, sFlip, gHuzx3d.flipWords);
}
//--------------------------------------------------------------------------------------------------
// huzx3dExit
// Desc		: HuC6273 を止める。HuC6261 には、HuC6270 がつながる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void huzx3dExit(void)
{
	huzx3dWait();
	aurora_write_reg(AURORA_RESET, AURORA_HARD_RESET);
}
