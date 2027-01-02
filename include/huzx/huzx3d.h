//--------------------------------------------------------------------------------------------------
// File		: huzx3d.h
// Desc		: huzx3d。HuC6273（AURORA）で、モデルを動かして描く、拡張ライブラリ
//			: リンクするときに -lhuzx3d -lhuz を足す（この順）
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
// 使い方:
//   1. huzx3dInit に、作業用のメモリ（ヒープ）を渡す。HuC6273 が使えるようになる。ほかの関数は、そのあとで使う
//   2. 材質、モデル、アニメーションコントローラーを作る。どれもヒープから取る
//   3. 毎フレーム、huzx3dAdvance で動きを進めて、huzx3dAddRenderOrder で描くモデルを並べて、huzx3dRender で描く
//      huzx3dPresent で、画面に出すように頼む。描き終わるのは待たないので、その間に次の計算をする
//   4. 場面が変わるときは、huzx3dReset で、作ったものを全部まとめて捨てる。1つずつ捨てることはできない
//
// 受け持つのは HuC6273 と、材質の色（HuC6261 のパレット）だけ。画面の重なり（NT_PRIORITY0 など）や、ほかのチップは、
// アプリが決める。割り込みは使わない
// Init から Exit までの間は、HuC6273 のレジスタ（aurora_*）を、アプリが直接書かないこと。頼んだものが、裏で動いている
// ひざなど、2つ以上のボーンにまたがる三角形は、HuC6273 を待つ間に、CPU が頂点を動かす。多いほど、CPU の時間を使う
// 1つのモデルで、またがる三角形のコマンドが 16384 語（頂点で 2000 くらい）を超えると、モデルは作れない
// ファイル（.amdl .amot .apic .clpk）は、huz-c62tool の modelconv と imageconv、huz-AME で作る。4バイトの境目に置くこと。
// .amot は、写さずにそのまま使うので、使っている間は消さないこと
//
// 座標は、X が右、Y が上、Z が手前。角度は、1周が 256。長さは、1m が 4096。割合と向きは、1.0 が 4096
// 計算があふれないように、座標は ±250m まで、1つのモデルの大きさは、ボーンから 30m までにすること

#ifndef	__HUZX_HUZX3D_H__
#define	__HUZX_HUZX3D_H__

#define	HUZX3D_ONE				(4096)						// 割合と向きの 1.0。長さの 1m
#define	HUZX3D_CM(cm)			((cm) * HUZX3D_ONE / 100)
#define	HUZX3D_ANGLE_ONE		(256)						// 1周
#define	HUZX3D_ORDER_MAX		(32)						// 1回の huzx3dRender で描けるモデルの数

// 向きと位置。点 p は、m × p + t に動く
typedef struct _HUZX3DMATRIX {
	int		m[3][3];
	int		t[3];
} HUZX3DMATRIX;

// 光。向きは、光の来るほう（長さ 1.0）。強さは 0〜HUZX3D_ONE
typedef struct _HUZX3DLIGHT {
	int		direction[3];
	int		diffuse;			// 拡散
	int		specular;			// 照り
	int		isScreen;			// 0 以外なら、画面から見た向き（huz-AME と同じ）。カメラが回っても、ついてくる
} HUZX3DLIGHT;

// 中身は、使う側からは見えない
typedef struct _HUZX3DMATERIAL	HUZX3DMATERIAL;
typedef struct _HUZX3DMODEL		HUZX3DMODEL;
typedef struct _HUZX3DANIMCTRL	HUZX3DANIMCTRL;

// 始めと終わり
int huzx3dInit(void *heap, int size);									// ヒープは4バイトの境目から。うまくいけば 0、負ならヒープが小さい
void huzx3dReset(void);													// 作ったものを全部捨てる。ヒープも、テクスチャのメモリも空になる
void huzx3dExit(void);													// HuC6273 を止める。HuC6261 には、HuC6270 がつながる
int huzx3dGetHeapFree(void);											// ヒープの残りのバイト数

// 材質。作れなければ 0
// 明るさと色の分け方（AURORA_PE_I4C5 など）は、画面全体で1つ。始めは I4C5 で、材質を作る前に決める
void huzx3dSetColorMode(int mode);
HUZX3DMATERIAL *huzx3dCreateMaterial(const unsigned short *apic, const unsigned short *clpk);	// 絵のある材質。分け方が違う絵は作れない
HUZX3DMATERIAL *huzx3dCreateColorMaterial(int color, const unsigned short *clpk);				// 絵のない材質。色の番号（C）。.clpk は 0 でもよい

void huzx3dSetMaterialHoles(HUZX3DMATERIAL *material, int holes);								// 網目にして、下を透かす。影などに使う。4x4 ドットのうち描かない所のビット（左上から右へ、ビット0、1……）。
																								// 0 なら網目なし。HUZX3D_HOLES_HALF は、1つおき
#define	HUZX3D_HOLES_HALF		(0xA5A5)
void huzx3dSetMaterialTwoSided(HUZX3DMATERIAL *material, int isTwoSided);						// 0 以外なら、裏向きの面も描く。髪やリボンなど、薄いものに使う。初めは 0。
																																// 頂点は増えないが、描くドットは増える。裏向きの面の明るさは、表と同じになる

// モデル。作れなければ 0。同じファイルから何個作っても、形は1つだけ置かれる
HUZX3DMODEL *huzx3dCreateModel(const unsigned short *amdl);
void huzx3dSetMaterial(HUZX3DMODEL *model, int no, HUZX3DMATERIAL *material);	// no は、modelconv が表示する材質の番号
void huzx3dSetWorld(HUZX3DMODEL *model, const HUZX3DMATRIX *world);				// 置く場所と向き
void huzx3dSetMask(HUZX3DMODEL *model, int isMask);							// 0 以外なら、絵を出さずに、奥行きだけを書く。材質は要らない。この後ろにあるものが隠れて、
																		// HuC6273 の下の画面（KING の BG など）が見える。BG で描いた床や壁に、3D のものを隠させるのに使う
int huzx3dGetBone(const HUZX3DMODEL *model, const char *name);					// ボーンの番号。なければ -1
void huzx3dGetBoneMatrix(const HUZX3DMODEL *model, int bone, HUZX3DMATRIX *out);	// 世界の中での、ボーンの向きと位置。物を持たせるのに使う

// アニメーションコントローラー。作れなければ 0。時刻は、1秒が 60
#define	HUZX3D_LOOP				(0)							// くり返す
#define	HUZX3D_ONCE				(1)							// 1回だけ。最後の姿勢で止まる
HUZX3DANIMCTRL *huzx3dCreateAnimController(HUZX3DMODEL *model);
void huzx3dPlayAnimation(HUZX3DANIMCTRL *ctrl, const unsigned short *amot, int mode, int fade);	// fade は、今の姿勢から移る時間。0 ならすぐ
void huzx3dSetAnimationSpeed(HUZX3DANIMCTRL *ctrl, int speed);									// HUZX3D_ONE が等倍
int huzx3dIsAnimationEnd(const HUZX3DANIMCTRL *ctrl);											// HUZX3D_ONCE の動きが終わっていれば 1
void huzx3dAdvance(HUZX3DANIMCTRL *ctrl, int ticks);											// 時間を進めて、モデルの姿勢を決める

// 描く
void huzx3dSetCamera(const HUZX3DMATRIX *view);							// 世界から、カメラへ
void huzx3dSetLens(int wide, int near_z, int far_z);					// 距離 1.0 のところで見える横幅の半分と、描く範囲。始めは 0.5、0.5m、50m
void huzx3dSetAmbient(int rate);										// 環境光
void huzx3dSetLight(int no, const HUZX3DLIGHT *light);					// no は 0 か 1。light が 0 なら消す
int huzx3dAddRenderOrder(HUZX3DMODEL *model);							// いっぱいなら -1。手前のものから並べると、速い
void huzx3dRender(void);												// 並べた順に描いて、並びを空にする
void huzx3dPresent(void);												// 描き終わったら、帰線期間に画面を切り替えるように頼む
int huzx3dGetFlipCount(void);											// 画面が切り替わったのを、ライブラリが確かめた回数。切り替えに合わせて、ほかのチップの画面を替えるのに使う
																		// 切り替わってから確かめるまでの間は、AURORA_IRQ_STATUS の AURORA_IRQ_PE_SYNC が立っている。割り込みの中で見てもよい
void huzx3dWait(void);													// 頼んだものが、全部終わるのを待つ。HuC6273 を直接使う前に呼ぶ

// 計算
int huzx3dSin(int angle);
int huzx3dCos(int angle);
void huzx3dMatrixIdentity(HUZX3DMATRIX *out);
void huzx3dMatrixRotateX(HUZX3DMATRIX *out, int angle);
void huzx3dMatrixRotateY(HUZX3DMATRIX *out, int angle);
void huzx3dMatrixRotateZ(HUZX3DMATRIX *out, int angle);
void huzx3dMatrixMultiply(HUZX3DMATRIX *out, const HUZX3DMATRIX *a, const HUZX3DMATRIX *b);	// b で動かしてから、a で動かす。out は別のもの

#endif	// __HUZX_HUZX3D_H__
