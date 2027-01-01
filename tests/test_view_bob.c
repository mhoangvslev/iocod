// The walk cycle and the camera bob, checked against the numbers of retail UO 1.51
#include "q_shared.h"
#include "bg_public.h"
#include "test.h"

#define RUN( cycle, fwd, side, flags, walking, msec ) \
	BG_AdvanceBobCycle( cycle, 190, 190, fwd, side, flags, walking, msec )

// One msec rounds to nothing, so long moves are used to compare the rates
static void TheCycleFollowsStanceAndDirection(void) {
	CHECK(RUN(0, 127, 0, 0, qfalse, 50) == 16);		// 0.335 a msec
	CHECK(RUN(0, 127, 0, 0, qfalse, 8) == 2);
	CHECK(BG_AdvanceBobCycle(0, 76, 190, 127, 0, 0, qtrue, 66) == 20);	// walk 0.305, at 0.4 speed
	CHECK(BG_AdvanceBobCycle(0, 133, 190, -127, 0, 0, qfalse, 50) == 18);	// back 0.36, at 0.7 speed
	CHECK(BG_AdvanceBobCycle(0, 123.5f, 190, 127, 0, PMF_DUCKED, qfalse, 50) == 17);	// crouch 0.34
	CHECK(BG_AdvanceBobCycle(0, 28.5f, 190, 127, 0, PMF_PRONE, qfalse, 61) == 15);	// prone 0.25
	CHECK(RUN(250, 127, 0, 0, qfalse, 50) == 10);
}

static void TheCycleFollowsTheSpeed(void) {
	CHECK(BG_AdvanceBobCycle(0, 95, 190, 127, 0, 0, qfalse, 50) == 8);
	CHECK(BG_AdvanceBobCycle(7, 0.5f, 190, 127, 0, 0, qfalse, 50) == 0);
	CHECK(BG_AdvanceBobCycle(7, 5, 190, 127, 0, 0, qfalse, 50) == 7);
	CHECK(BG_AdvanceBobCycle(0, 190, 190, 0, 0, 0, qfalse, 50) == 16);	// sliding, no keys
}

static void Camera(int cycle, float vert, float side) {
	float v, s;

	BG_ViewBob(cycle, 190, 0.007f, 8, &v, &s);
	CHECK(fabs(v - vert) < 0.01f);
	CHECK(fabs(s - side) < 0.01f);
}

static void TheCameraSwingsAsRetail(void) {
	Camera(0, 0.1995f, 0);
	Camera(32, 0.798f, 0.943f);
	Camera(64, 0.187f, 1.330f);
	Camera(96, -1.197f, 0.932f);
	Camera(192, 0.162f, -1.330f);
}

static void TheCameraBobIsCapped(void) {
	float v, s;

	BG_ViewBob(64, 10000, 0.007f, 8, &v, &s);
	CHECK(fabs(s - 8) < 0.01f);
	BG_ViewBob(64, 0, 0.007f, 8, &v, &s);
	CHECK(v == 0 && s == 0);
}

static void Gun(int cycle, float pitch, float yaw, float roll) {
	vec3_t a;

	BG_GunBob(cycle, 190, 0.007f, a);
	CHECK(fabs(a[PITCH] - pitch) < 0.01f);
	CHECK(fabs(a[YAW] - yaw) < 0.01f);
	CHECK(fabs(a[ROLL] - roll) < 0.01f);
}

static void TheGunSwingsAsRetail(void) {
	vec3_t a;

	Gun(0, -0.128f, -0.150f, 0);
	Gun(64, 0.191f, -0.150f, 0);
	Gun(160, -0.027f, 0.213f, -0.287f);	// it only rolls to one side
	BG_GunBob(64, 100000, 0.007f, a);
	CHECK(fabs(a[YAW]) <= 10.01f);
}

int main(void) {
	TheGunSwingsAsRetail();
	TheCycleFollowsStanceAndDirection();
	TheCycleFollowsTheSpeed();
	TheCameraSwingsAsRetail();
	TheCameraBobIsCapped();
	return TEST_RESULT();
}
