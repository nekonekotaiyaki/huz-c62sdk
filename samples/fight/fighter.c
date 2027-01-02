//--------------------------------------------------------------------------------------------------
// File		: fighter.c
// Desc		: 2頭の動き
//			: 手前に出るほうを上位の HuC6270 に、奥のほうを下位に描く。技を出したほうが、手前になる
//			: 入れ替えは、どちらのチップの表に書くかを変えるだけ。2個同時に、次の画面から変わる
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "../psg/psg.h"
#include "file.h"
#include "fighter.h"
#include "screen.h"
#include "seat.h"
#include "sprite.h"
#include "stage.h"

#define	ONE					(256)
#define	START_DISTANCE		(140)
#define	BODY				(78)				// これより近づけない。顔や足は重なる
#define	EDGE				(46)				// 画面の端から、ここまで
#define	PUSH_POWER			(1300)				// 当たったほうが、飛ばされる速さ
#define	PUSH_BACK			(500)				// 当てたほう
#define	HIT_STOP			(7)					// 当たった瞬間、止めるフレーム数
#define	SPARK_X				(50)				// 火花を出す、当てたほうからの距離

#define	EFFECT_MAX			(4)
#define	EFFECT_SPARK		(0)					// effect.anm の並び
#define	EFFECT_DUST			(1)
#define	FORM_SHADOW			(8)					// effect.frm の、影
#define	WALK_DUST			(12)				// 歩いている間、土煙を出す間隔

const ANIMAL gSmilodon = {
	"スミロドン", gSmilodonSsg, gSmilodonFrm, gSmilodonAnm, 440,
	{ { 2, 104, 12, 1300, 52 }, { 1, 100, 7, 300, 40 } }		// 飛びかかる、爪
};
const ANIMAL gMoa = {
	"モア", gMoaSsg, gMoaFrm, gMoaAnm, 360,
	{ { 1, 98, 13, 200, 62 }, { 1, 102, 7, 700, 54 } }			// 蹴る、つつく
};

static FIGHTER sFighters[FIGHTER_COUNT];
static EFFECT sEffects[EFFECT_MAX];
static int sFront;						// 手前にいるほう
static int sStop;						// 止めている残りのフレーム数
static int sCamera;
static int sFrame;

static int IsAttack(const FIGHTER *fighter);
static void AddEffect(int motion, int x, int y);
static void Act(FIGHTER *fighter, int no, int input);
static void Move(FIGHTER *fighter);
static void Hit(FIGHTER *fighter, FIGHTER *enemy);
static void KeepApart(void);

//--------------------------------------------------------------------------------------------------
// IsAttack
// Desc		: 技を出している途中か
// Param	: 1頭
// Return	: 途中なら 0 以外
//--------------------------------------------------------------------------------------------------
static int IsAttack(const FIGHTER *fighter)
{
	return ((fighter->anime.motion == MOTION_ATTACK1) || (fighter->anime.motion == MOTION_ATTACK2));
}
//--------------------------------------------------------------------------------------------------
// AddEffect
// Desc		: 火花か土煙を出す。空きがなければ、出さない
// Param	: EFFECT_SPARK か EFFECT_DUST
//			: 舞台での X
//			: 画面の Y
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void AddEffect(int motion, int x, int y)
{
	EFFECT *effect;
	int i;

	for (i = 0; i < EFFECT_MAX; i++) {
		effect = &sEffects[i];
		if (!effect->isLive) {
			effect->x = x;
			effect->y = y;
			effect->isLive = 1;
			animeStart(&effect->anime, gEffectAnm, motion);
			return;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// Act
// Desc		: 入力で、動きを変える。技と、痛がっている間は、終わるまで変えられない
// Param	: 1頭
//			: 番号
//			: INPUT_*
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Act(FIGHTER *fighter, int no, int input)
{
	int motion;

	if (fighter->anime.motion >= MOTION_WIN) {
		return;
	}
	if ((IsAttack(fighter) || (fighter->anime.motion == MOTION_HURT)) && !animeIsEnd(&fighter->anime)) {
		return;
	}
	fighter->isLeft = (fighter->x > sFighters[no ^ 1].x);
	if ((input & (INPUT_ATTACK1 | INPUT_ATTACK2)) != 0) {
		animeStart(&fighter->anime, fighter->animal->anm, ((input & INPUT_ATTACK1) != 0) ? MOTION_ATTACK1 : MOTION_ATTACK2);
		fighter->isHit = 0;
		sFront = no;					// 技を出したほうが、手前
		psgPlaySe(gSwingPsg);
		return;
	}
	motion = MOTION_IDLE;
	if ((input & INPUT_LEFT) != 0) {
		fighter->x -= fighter->animal->walk;
		motion = MOTION_WALK;
	}
	else if ((input & INPUT_RIGHT) != 0) {
		fighter->x += fighter->animal->walk;
		motion = MOTION_WALK;
	}
	if ((motion == MOTION_WALK) && ((sFrame % WALK_DUST) == no * (WALK_DUST / 2))) {
		AddEffect(EFFECT_DUST, (fighter->x >> 8) + (fighter->isLeft ? 24 : -24), STAGE_GROUND + 2);
	}
	animeChange(&fighter->anime, motion);
}
//--------------------------------------------------------------------------------------------------
// Move
// Desc		: 技の踏み込みと、飛ばされた勢いで動かす
// Param	: 1頭
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Move(FIGHTER *fighter)
{
	const ATTACK *attack;

	if (IsAttack(fighter)) {
		attack = &fighter->animal->attacks[fighter->anime.motion - MOTION_ATTACK1];
		if ((fighter->anime.frame > 0) && (fighter->anime.frame <= attack->frame) && !fighter->isHit) {
			fighter->x += fighter->isLeft ? -attack->step : attack->step;
		}
	}
	fighter->x += fighter->push;
	fighter->push = fighter->push * 7 / 8;
}
//--------------------------------------------------------------------------------------------------
// Hit
// Desc		: 技が当たったか調べて、当たっていれば、相手を飛ばす
// Param	: 当てるほう
//			: 当てられるほう
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Hit(FIGHTER *fighter, FIGHTER *enemy)
{
	const ATTACK *attack;
	int side;

	if (!IsAttack(fighter) || fighter->isHit || (enemy->anime.motion >= MOTION_WIN)) {
		return;
	}
	attack = &fighter->animal->attacks[fighter->anime.motion - MOTION_ATTACK1];
	side = fighter->isLeft ? -1 : 1;
	if ((fighter->anime.frame != attack->frame) || (fighterDistance() > attack->reach) || ((enemy->x - fighter->x) * side < 0)) {
		return;
	}
	fighter->isHit = 1;
	fighter->push = -side * PUSH_BACK;
	enemy->push = side * PUSH_POWER;
	enemy->life -= attack->damage;
	if (enemy->life < 0) {
		enemy->life = 0;
	}
	animeStart(&enemy->anime, enemy->animal->anm, MOTION_HURT);
	sStop = HIT_STOP;
	AddEffect(EFFECT_SPARK, (fighter->x >> 8) + side * SPARK_X, STAGE_GROUND - attack->hitY);
	psgPlaySe(gHitPsg);
}
//--------------------------------------------------------------------------------------------------
// KeepApart
// Desc		: 近づきすぎたら、半分ずつ離す。舞台の端と、画面の端からも出さない
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void KeepApart(void)
{
	FIGHTER *left;
	FIGHTER *right;
	int over;
	int min;
	int max;

	left = &sFighters[(sFighters[0].x <= sFighters[1].x) ? 0 : 1];
	right = &sFighters[(sFighters[0].x <= sFighters[1].x) ? 1 : 0];
	min = (sCamera + EDGE) * ONE;
	max = (sCamera + SCREEN_WIDTH - EDGE) * ONE;

	over = BODY * ONE - (right->x - left->x);
	if (over > 0) {
		left->x -= over / 2;
		right->x += over / 2;
	}
	if (left->x < min) {
		left->x = min;
		if (right->x < min + BODY * ONE) {		// 端では、もう一方だけが離れる
			right->x = min + BODY * ONE;
		}
	}
	if (right->x > max) {
		right->x = max;
		if (left->x > max - BODY * ONE) {
			left->x = max - BODY * ONE;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// fighterStart
// Desc		: 2頭を、向かい合わせる
// Param	: 左に立つほう
//			: 右に立つほう
// Return	: なし
//--------------------------------------------------------------------------------------------------
void fighterStart(const ANIMAL *player, const ANIMAL *enemy)
{
	FIGHTER *fighter;
	int i;

	sFighters[0].animal = player;
	sFighters[1].animal = enemy;
	for (i = 0; i < FIGHTER_COUNT; i++) {
		fighter = &sFighters[i];
		fighter->x = (STAGE_WIDTH / 2 + (i * 2 - 1) * START_DISTANCE / 2) * ONE;
		fighter->push = 0;
		fighter->life = FIGHTER_LIFE;
		fighter->isLeft = i;
		fighter->isHit = 0;
		animeStart(&fighter->anime, fighter->animal->anm, MOTION_IDLE);
	}
	for (i = 0; i < EFFECT_MAX; i++) {
		sEffects[i].isLive = 0;
	}
	sFront = 0;
	sStop = 0;
	sFrame = 0;
	sCamera = (STAGE_WIDTH - SCREEN_WIDTH) / 2;
}
//--------------------------------------------------------------------------------------------------
// fighterUpdate
// Desc		: 1フレーム進める
// Param	: 左から始めたほうの入力（INPUT_*）
//			: もう一方の入力
// Return	: なし
//--------------------------------------------------------------------------------------------------
void fighterUpdate(int input0, int input1)
{
	int camera;
	int i;

	sFrame++;
	for (i = 0; i < EFFECT_MAX; i++) {
		if (sEffects[i].isLive) {
			animeUpdate(&sEffects[i].anime);
			sEffects[i].isLive = !animeIsEnd(&sEffects[i].anime);
		}
	}
	if (sStop > 0) {
		sStop--;
		return;
	}
	Act(&sFighters[0], 0, input0);
	Act(&sFighters[1], 1, input1);
	for (i = 0; i < FIGHTER_COUNT; i++) {
		Move(&sFighters[i]);
		animeUpdate(&sFighters[i].anime);
	}
	KeepApart();
	Hit(&sFighters[sFront], &sFighters[sFront ^ 1]);		// 同時なら、手前のほうが勝つ
	Hit(&sFighters[sFront ^ 1], &sFighters[sFront]);

	camera = ((sFighters[0].x + sFighters[1].x) >> 9) - SCREEN_WIDTH / 2;
	sCamera = (camera < 0) ? 0 : ((camera > STAGE_WIDTH - SCREEN_WIDTH) ? (STAGE_WIDTH - SCREEN_WIDTH) : camera);
}
//--------------------------------------------------------------------------------------------------
// fighterDraw
// Desc		: スプライトの表と、舞台の表を作って送る
//			: 上位のチップには、火花と、手前の1頭。下位には、奥の1頭と、2頭の影
//			: 下位は、1ラインに並ぶのが、1頭で8枚（16ドット単位）、影が4枚ずつで、ちょうどチップの上限の16枚
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void fighterDraw(void)
{
	const FIGHTER *fighter;
	const EFFECT *effect;
	int chip;
	int shake;
	int pattern;
	int form;
	int i;

	shake = (sStop & 1) * (sStop / 2);			// 当たった瞬間、画面を揺らす
	spriteBegin();
	for (i = 0; i < EFFECT_MAX; i++) {
		effect = &sEffects[i];
		if (effect->isLive) {
			spriteForm(SCREEN_FRONT, gEffectFrm, animeForm(&effect->anime), effect->x - sCamera, effect->y - shake, SPRITE_PATTERN(SCREEN_VRAM_EFFECT(SCREEN_FRONT)), 0);
		}
	}
	for (i = 0; i < FIGHTER_COUNT; i++) {
		fighter = &sFighters[i];
		chip = (i == sFront) ? SCREEN_FRONT : SCREEN_BACK;
		form = animeForm(&fighter->anime);
		pattern = seatGet(chip, fighter->animal->ssg, fighter->animal->frm, form);
		spriteForm(chip, fighter->animal->frm, form, (fighter->x >> 8) - sCamera + (fighter->isLeft ? -1 : 1) * animeX(&fighter->anime),
			STAGE_GROUND + animeY(&fighter->anime) - shake, pattern, fighter->isLeft);
	}
	for (i = 0; i < FIGHTER_COUNT; i++) {
		spriteForm(SCREEN_BACK, gEffectFrm, FORM_SHADOW, (sFighters[i].x >> 8) - sCamera, STAGE_GROUND + 1 - shake, SPRITE_PATTERN(SCREEN_VRAM_EFFECT(SCREEN_BACK)), 0);
	}
	spriteSend();
	stageDraw(sCamera, shake);
}
//--------------------------------------------------------------------------------------------------
// fighterPose
// Desc		: 勝ち負けの格好をさせる
// Param	: 番号
//			: MOTION_WIN か MOTION_DOWN
// Return	: なし
//--------------------------------------------------------------------------------------------------
void fighterPose(int no, int motion)
{
	animeStart(&sFighters[no].anime, sFighters[no].animal->anm, motion);
}
//--------------------------------------------------------------------------------------------------
// fighterGet
// Desc		: 1頭の様子
// Param	: 番号
// Return	: 1頭
//--------------------------------------------------------------------------------------------------
const FIGHTER *fighterGet(int no)
{
	return (&sFighters[no]);
}
//--------------------------------------------------------------------------------------------------
// fighterFront
// Desc		: 今、手前（上位の HuC6270）にいるほう
// Param	: なし
// Return	: 番号
//--------------------------------------------------------------------------------------------------
int fighterFront(void)
{
	return (sFront);
}
//--------------------------------------------------------------------------------------------------
// fighterDistance
// Desc		: 2頭の距離
// Param	: なし
// Return	: ドット
//--------------------------------------------------------------------------------------------------
int fighterDistance(void)
{
	int distance;

	distance = (sFighters[1].x - sFighters[0].x) >> 8;
	return ((distance < 0) ? -distance : distance);
}
