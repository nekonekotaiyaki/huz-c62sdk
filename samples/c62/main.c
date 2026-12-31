//--------------------------------------------------------------------------------------------------
// File		: main.c
// Desc		: C62 を、いろいろな向きから眺める
// License	: zlib（全文は LICENSE）
//--------------------------------------------------------------------------------------------------
#include "loco.h"
#include "model.h"
#include "pad.h"
#include "view.h"

#define	TARGET_Y			(CM(190))	// 見るところの高さ
#define	YAW_START			(-40)
#define	PITCH_START			(8)
#define	PITCH_MIN			(1)
#define	PITCH_MAX			(56)
#define	DISTANCE_START		(CM(2300))
#define	DISTANCE_MIN		(CM(1700))
#define	DISTANCE_MAX		(CM(4500))
#define	DISTANCE_STEP		(CM(30))
#define	SPEED_START			(24)		// 1回で進む、動輪の角度 × LOCO_WHEEL_ONE
#define	SPEED_MAX			(160)
#define	SPEED_STEP			(4)

#define	TRACK_HALF			(CM(1350))	// 線路の長さの半分
#define	SLEEPER_STEP		(CM(75))

static MODEL sTrack;

static void MakeTrack(void);

//--------------------------------------------------------------------------------------------------
// MakeTrack
// Desc		: 線路。砂利、枕木、レール
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void MakeTrack(void)
{
	int x;

	modelBegin();
	modelColor(COLOR_BALLAST);
	modelBox(-TRACK_HALF, TRACK_HALF, CM(-60), CM(-22), CM(-190), CM(190), FACE_X0 | FACE_X1 | FACE_Y1 | FACE_Z0 | FACE_Z1);
	modelColor(COLOR_SLEEPER);
	for (x = -TRACK_HALF + SLEEPER_STEP / 2; x < TRACK_HALF; x += SLEEPER_STEP) {
		modelBox(x - CM(11), x + CM(11), CM(-22), CM(-14), CM(-110), CM(110), FACE_Y1);
	}
	modelColor(COLOR_SILVER);
	modelBox(-TRACK_HALF, TRACK_HALF, CM(-14), 0, CM(55), CM(62), FACE_Y1 | FACE_Z0 | FACE_Z1);
	modelBox(-TRACK_HALF, TRACK_HALF, CM(-14), 0, CM(-62), CM(-55), FACE_Y1 | FACE_Z0 | FACE_Z1);
	modelEnd(&sTrack);
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: 入り口。戻ると、起動コードの exit で終わる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void main(void)
{
	MATRIX matrix;
	int distance;
	int yaw;
	int pitch;
	int speed;
	int wheel;
	int pad;

	viewInit();
	modelInit();
	locoInit();
	MakeTrack();
	padInit();

	yaw = YAW_START;
	pitch = PITCH_START;
	distance = DISTANCE_START;
	speed = SPEED_START;
	wheel = 0;
	do {
		padUpdate();
		pad = padNow();
		if ((pad & KPORT_PAD_LEFT) != 0) {
			yaw--;
		}
		if ((pad & KPORT_PAD_RIGHT) != 0) {
			yaw++;
		}
		if (((pad & KPORT_PAD_UP) != 0) && (pitch < PITCH_MAX)) {
			pitch++;
		}
		if (((pad & KPORT_PAD_DOWN) != 0) && (pitch > PITCH_MIN)) {
			pitch--;
		}
		if (((pad & KPORT_PAD_1) != 0) && (distance > DISTANCE_MIN)) {
			distance -= DISTANCE_STEP;
		}
		if (((pad & KPORT_PAD_2) != 0) && (distance < DISTANCE_MAX)) {
			distance += DISTANCE_STEP;
		}
		if (((pad & KPORT_PAD_3) != 0) && (speed > -SPEED_MAX)) {
			speed -= SPEED_STEP;
		}
		if (((pad & KPORT_PAD_4) != 0) && (speed < SPEED_MAX)) {
			speed += SPEED_STEP;
		}
		wheel = (wheel + speed) & (ANGLE_ONE * LOCO_WHEEL_ONE * 128 - 1);

		viewCamera(0, TARGET_Y, yaw, pitch, distance);
		matrixIdentity(&matrix);
		viewDraw(&sTrack, &matrix);
		locoDraw(0, wheel);
		viewUpdate();
	} while ((padTrigger() & KPORT_PAD_SELECT) == 0);

	viewExit();
}
