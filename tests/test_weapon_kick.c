// Recoil, against the arithmetic of the stock game
#include <math.h>
#include "q_shared.h"
#include "bg_kick_cod1.h"
#include "test.h"

static weaponDef_t def;
static weaponKick_t kick;

#define NEAR(a, b) CHECK(fabs((a) - (b)) < 0.001f)

static void Setup(void) {
	memset(&def, 0, sizeof(def));
	memset(&kick, 0, sizeof(kick));
}

static const float middle[4] = { 0.5f, 0.5f, 0.5f, 0.5f };

static void ReadsTheKickValues(void) {
	Stub_SetFile("weapons/mp/test_mp", "WEAPONFILE\\hipViewKickPitchMin\\30\\adsViewKickCenterSpeed\\1200"
		"\\hipGunKickAccel\\800\\gunMaxYaw\\7\\aimDownSight\\1");
	CHECK(BG_ParseWeaponDef("test_mp", &def));
	CHECK(def.hipViewKickPitchMin == 30);
	CHECK(def.adsViewKickCenterSpeed == 1200);
	CHECK(def.hipGunKickAccel == 800);
	CHECK(def.gunMaxYaw == 7);
	CHECK(def.aimDownSight == 1);
}

static void AShotSetsTheViewVelocityAndAddsToTheGuns(void) {
	Setup();
	def.hipViewKickPitchMin = 30;
	def.hipViewKickPitchMax = 50;
	def.hipViewKickYawMin = -10;
	def.hipViewKickYawMax = 30;
	def.hipGunKickPitchMin = 2;
	def.hipGunKickPitchMax = 4;
	def.hipGunKickYawMin = 6;
	def.hipGunKickYawMax = 8;
	kick.viewVel[PITCH] = 5;
	kick.gunVel[PITCH] = 1;
	BG_WeaponKickFire(&kick, &def, 0, middle);
	NEAR(kick.viewVel[PITCH], -40);		// up, and set rather than added
	NEAR(kick.viewVel[YAW], 10);
	NEAR(kick.viewVel[ROLL], -5);
	NEAR(kick.gunVel[PITCH], 4);
	NEAR(kick.gunVel[YAW], 7);
}

// the view takes the sight values only with the sights fully up, the gun at once
static void PicksTheSightValues(void) {
	Setup();
	def.hipViewKickPitchMin = def.hipViewKickPitchMax = 40;
	def.adsViewKickPitchMin = def.adsViewKickPitchMax = 10;
	def.hipGunKickPitchMin = def.hipGunKickPitchMax = 4;
	def.adsGunKickPitchMin = def.adsGunKickPitchMax = 1;
	BG_WeaponKickFire(&kick, &def, 0.5f, middle);
	NEAR(kick.viewVel[PITCH], -40);
	NEAR(kick.gunVel[PITCH], 1);
	BG_WeaponKickFire(&kick, &def, 1, middle);
	NEAR(kick.viewVel[PITCH], -10);
}

static void TheViewRisesFastAndComesBackSlowly(void) {
	int msec, peak = 0;
	float top = 0;

	Setup();
	def.hipViewKickCenterSpeed = 1000;
	kick.viewVel[PITCH] = -40;
	BG_WeaponKickStep(&kick, &def, 0, 5);
	NEAR(kick.viewAngles[PITCH], -0.175f);
	BG_WeaponKickStep(&kick, &def, 0, 5);
	NEAR(kick.viewAngles[PITCH], -0.325f);

	for (msec = 15; msec <= 3000; msec += 5) {
		BG_WeaponKickStep(&kick, &def, 0, 5);
		if (kick.viewAngles[PITCH] < top) {
			top = kick.viewAngles[PITCH];
			peak = msec;
		}
		if (!kick.viewAngles[PITCH]) {
			break;
		}
	}
	CHECK(peak == 40 || peak == 35);
	CHECK(msec > 3 * peak && msec < 3000);
	CHECK(kick.viewVel[PITCH] == 0);
}

static void TheViewStopsAtTenDegrees(void) {
	Setup();
	kick.viewVel[PITCH] = -10000;
	BG_WeaponKickStep(&kick, &def, 0, 5);
	NEAR(kick.viewAngles[PITCH], -10);
}

// frames are cut into 5 msec pieces, so the frame rate does not change the kick
static void DoesNotDependOnTheFrameRate(void) {
	weaponKick_t once;
	int i;

	Setup();
	def.hipViewKickCenterSpeed = 1000;
	def.aimDownSight = 1;
	def.gunMaxPitch = 10;
	def.hipGunKickSpeedMax = 1000;
	def.hipGunKickAccel = 1000;
	kick.viewVel[PITCH] = -40;
	kick.gunVel[PITCH] = 100;
	once = kick;
	BG_WeaponKickStep(&once, &def, 0, 20);
	for (i = 0; i < 4; i++) {
		BG_WeaponKickStep(&kick, &def, 0, 5);
	}
	NEAR(once.viewAngles[PITCH], kick.viewAngles[PITCH]);
	NEAR(once.gunAngles[PITCH], kick.gunAngles[PITCH]);
}

static void TheGunSpringsBack(void) {
	Setup();
	def.aimDownSight = 1;
	def.gunMaxPitch = 10;
	def.hipGunKickSpeedMax = 1000;
	def.hipGunKickAccel = 1000;
	def.hipGunKickSpeedDecay = 2;
	def.hipGunKickStaticDecay = 100;
	kick.gunVel[PITCH] = 100;
	BG_WeaponKickStep(&kick, &def, 0, 5);
	NEAR(kick.gunAngles[PITCH], 0.5f);
	NEAR(kick.gunVel[PITCH], 93.55f);

	Setup();
	def.aimDownSight = 1;
	def.gunMaxPitch = 0.3f;
	def.hipGunKickSpeedMax = 1000;
	def.hipGunKickAccel = 1000;
	kick.gunVel[PITCH] = 100;
	BG_WeaponKickStep(&kick, &def, 0, 5);
	NEAR(kick.gunAngles[PITCH], 0.3f);
	NEAR(kick.gunVel[PITCH], -5);
}

int main(void) {
	ReadsTheKickValues();
	AShotSetsTheViewVelocityAndAddsToTheGuns();
	PicksTheSightValues();
	TheViewRisesFastAndComesBackSlowly();
	TheViewStopsAtTenDegrees();
	DoesNotDependOnTheFrameRate();
	TheGunSpringsBack();
	return TEST_RESULT();
}
