// A machine gun fixed to the map, as read from the stock game module
#include <math.h>
#include "q_shared.h"
#include "bg_public.h"
#include "bg_turret.h"
#include "test.h"

static const turretArcs_t arcs = { 55, 45, 40, 25 };	// left, right, top, bottom

static void TestAim(void) {
	vec3_t view, gun;

	// inside the arcs the gun follows the view, relative to where it was placed
	VectorSet(view, 10, 110, 0);
	BG_TurretAim(view, 90, &arcs, gun);
	CHECK(fabs(gun[PITCH] - 10) < 0.01f && fabs(gun[YAW] - 20) < 0.01f);

	// yaw runs from -rightarc to +leftarc, pitch from -toparc to +bottomarc
	VectorSet(view, 80, 200, 0);
	BG_TurretAim(view, 90, &arcs, gun);
	CHECK(gun[PITCH] == 25 && gun[YAW] == 55);
	VectorSet(view, -80, 0, 0);
	BG_TurretAim(view, 90, &arcs, gun);
	CHECK(gun[PITCH] == -40 && gun[YAW] == -45);

	// across the wrap of the angles
	VectorSet(view, 0, -170, 0);
	BG_TurretAim(view, 175, &arcs, gun);
	CHECK(fabs(gun[YAW] - 15) < 0.01f);
}

// the gun at the origin faces east, the player stands behind it
static void TestCanUse(void) {
	vec3_t gun = { 0, 0, 40 }, aim = { 0, 0, 50 };
	vec3_t feet = { -50, 0, 0 }, eye = { -50, 0, 60 };
	vec3_t forward = { 0.98f, 0, -0.2f };

	CHECK(BG_TurretCanUse(eye, forward, feet, qtrue, gun, aim, 0, &arcs));
	CHECK(!BG_TurretCanUse(eye, forward, feet, qfalse, gun, aim, 0, &arcs));	// in the air

	{	// looking away
		vec3_t away = { 0, 1, 0 };
		CHECK(!BG_TurretCanUse(eye, away, feet, qtrue, gun, aim, 0, &arcs));
	}
	{	// too far: 128 units from the eye
		vec3_t farFeet = { -130, 0, 0 }, farEye = { -130, 0, 60 };
		CHECK(!BG_TurretCanUse(farEye, forward, farFeet, qtrue, gun, aim, 0, &arcs));
	}
	{	// in front of the gun
		vec3_t frontFeet = { 50, 0, 0 }, frontEye = { 50, 0, 60 };
		vec3_t back = { -0.98f, 0, -0.2f };
		CHECK(!BG_TurretCanUse(frontEye, back, frontFeet, qtrue, gun, aim, 0, &arcs));
	}
	{	// the gun below the player's feet
		vec3_t highFeet = { -50, 0, 41 }, highEye = { -50, 0, 101 };
		vec3_t down = { 0.7f, 0, -0.7f };
		CHECK(!BG_TurretCanUse(highEye, down, highFeet, qtrue, gun, aim, 0, &arcs));
	}
}

// frames of 50 ms, as the server runs; the number of shots
static int Fire(turretHeat_t *heat, int fireMsec, qboolean held, int frames) {
	int shots = 0;

	while (frames--) {
		if (BG_TurretStep(heat, fireMsec, 0.02f, 0.01f, held, 50) & TURRET_SHOT)
			shots++;
	}
	return shots;
}

static void TestHeat(void) {
	turretHeat_t heat = { 0 };
	int shots;

	// the MG42 fires every frame, a slower gun every third
	CHECK(Fire(&heat, 50, qtrue, 20) == 20);
	memset(&heat, 0, sizeof(heat));
	CHECK(Fire(&heat, 120, qtrue, 30) == 10);

	// about five seconds of fire overheats it
	memset(&heat, 0, sizeof(heat));
	for (shots = 0; shots < 200 && !heat.overheated;)
		shots += Fire(&heat, 50, qtrue, 1);
	CHECK(shots >= 99 && shots <= 102);
	CHECK(heat.overheated);

	// it cools to half, 2.5 seconds, before it fires again
	CHECK(Fire(&heat, 50, qtrue, 45) == 0);
	CHECK(Fire(&heat, 50, qtrue, 10) > 0);
	CHECK(!heat.overheated);

	// and cools down by itself
	Fire(&heat, 50, qfalse, 200);
	CHECK(heat.heat == 0);
}

// the stock scripts show the heat bar only while isalive(gun)
static void TestHealth(void) {
	CHECK(BG_TurretHealth(0) == 100);
	CHECK(BG_TurretHealth(-5) == 100);
	CHECK(BG_TurretHealth(450) == 450);
}

int main(void) {
	TestHealth();
	TestAim();
	TestCanUse();
	TestHeat();
	return TEST_RESULT();
}
