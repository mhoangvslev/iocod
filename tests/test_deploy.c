// Deploying a light machine gun, as read from the stock game module
#include <math.h>
#include "q_shared.h"
#include "bg_public.h"
#include "bg_weapon_cod1.h"
#include "test.h"

#define CONTENTS_HMG_STAND	0x4000
#define CONTENTS_HMG_CROUCH	0x400000

static float floorZ;
static int ledge;
static int yaw, pitch;	// where the mouse points, degrees

// A flat floor, the player's origin at the feet
static void Trace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask) {
	float bottom = start[2] + mins[2], endBottom = end[2] + mins[2];
	int i;

	(void)maxs;
	(void)passEntityNum;
	(void)contentMask;
	memset(tr, 0, sizeof(*tr));
	tr->fraction = 1.0f;
	if (endBottom < floorZ && endBottom < bottom) {
		tr->fraction = (bottom - floorZ - 0.125f) / (bottom - endBottom);
		if (tr->fraction < 0)
			tr->fraction = 0;
		tr->plane.normal[2] = 1;
		tr->entityNum = ENTITYNUM_WORLD;
	}
	for (i = 0; i < 3; i++)
		tr->endpos[i] = start[i] + tr->fraction * (end[i] - start[i]);
}

static int PointContents(const vec3_t point, int passEntityNum) {
	(void)point;
	(void)passEntityNum;
	// a sandbag's mount surface just ahead of a player facing east
	return point[0] > 10 ? ledge : 0;
}

static playerState_t ps;
static int now;

static void Spawn(void) {
	memset(&ps, 0, sizeof(ps));
	floorZ = 0;
	ps.origin[2] = 0.125f;
	ps.speed = 190;
	ps.gravity = 800;
	ps.stats[STAT_HEALTH] = ps.stats[STAT_MAX_HEALTH] = 100;
	ps.groundEntityNum = ENTITYNUM_WORLD;
	now = 10000;
	ps.commandTime = now;
	ps.stats[STAT_DEPLOY] = DEPLOY_LMG;
	ledge = 0;
	yaw = pitch = 0;
}

static void Hold(int msec, int forward, int right, int up, int buttons) {
	pmove_t pm;
	int t;

	memset(&pm, 0, sizeof(pm));
	pm.ps = &ps;
	pm.trace = Trace;
	pm.pointcontents = PointContents;
	pm.tracemask = MASK_PLAYERSOLID;
	for (t = 0; t < msec; t += 8) {
		now += 8;
		pm.cmd.serverTime = now;
		pm.cmd.forwardmove = forward;
		pm.cmd.rightmove = right;
		pm.cmd.upmove = up;
		pm.cmd.buttons = buttons;
		pm.cmd.angles[YAW] = ANGLE2SHORT(yaw);
		pm.cmd.angles[PITCH] = ANGLE2SHORT(pitch);
		Pmove(&pm);
	}
}

static qboolean Deployed(void) {
	return (ps.stats[STAT_DEPLOY] & DEPLOY_ON) ? qtrue : qfalse;
}

static qboolean Flag(int flag) {
	return (ps.pm_flags & flag) ? qtrue : qfalse;
}

static void AimingDeploysProne(void) {
	Spawn();
	Hold(200, 0, 0, 0, 0);
	CHECK(!Deployed());
	Hold(200, 0, 0, 0, BUTTON_ADS);
	CHECK(Deployed() && Flag(PMF_PRONE));
	Hold(200, 0, 0, 0, 0);
	CHECK(!Deployed() && Flag(PMF_PRONE));	// stays lying down
}

// the sights key is also "toggle cl_run", which running clears
static void HoldsStillWhileDeployed(void) {
	float x;

	Spawn();
	Hold(500, 0, 0, 0, BUTTON_WALKING);
	x = ps.origin[0];
	Hold(1000, 127, 0, 127, BUTTON_WALKING | BUTTON_SPRINT);
	CHECK(Deployed() && Flag(PMF_PRONE));
	CHECK(fabs(ps.origin[0] - x) < 1 && ps.origin[2] < 1);
	Hold(200, 0, 0, 0, BUTTON_WALKING | BUTTON_STAND);
	CHECK(Flag(PMF_PRONE));
}

static void OnlyAnLmgDeploys(void) {
	Spawn();
	ps.stats[STAT_DEPLOY] = 0;
	Hold(200, 0, 0, 0, BUTTON_ADS);
	CHECK(!Deployed() && !Flag(PMF_PRONE));

	// putting it away ends it
	Spawn();
	Hold(200, 0, 0, 0, BUTTON_ADS);
	ps.stats[STAT_DEPLOY] &= ~DEPLOY_LMG;
	Hold(8, 0, 0, 0, BUTTON_ADS);
	CHECK(!Deployed());
}

// "setup your weapon" shows at a mount, until the gun is set down
static void PromptsAtAMount(void) {
	Spawn();
	CHECK(!BG_MountPrompt(&ps, PointContents));
	ledge = 0x4000;		// a standing mount surface
	CHECK(BG_MountPrompt(&ps, PointContents));
	ps.viewangles[YAW] = 180;
	CHECK(!BG_MountPrompt(&ps, PointContents));
	ps.viewangles[YAW] = 0;
	ps.stats[STAT_DEPLOY] |= DEPLOY_ON;
	CHECK(!BG_MountPrompt(&ps, PointContents));
	ps.stats[STAT_DEPLOY] = 0;
	CHECK(!BG_MountPrompt(&ps, PointContents));
}

static void NeedsTheGround(void) {
	Spawn();
	ps.origin[2] = 200;
	ps.groundEntityNum = ENTITYNUM_NONE;
	Hold(8, 0, 0, 0, BUTTON_ADS);
	CHECK(!Deployed());
}

static void MountsStandingAndCrouched(void) {
	Spawn();
	ledge = CONTENTS_HMG_STAND;
	Hold(200, 0, 0, 0, BUTTON_ADS);
	CHECK(Deployed() && !Flag(PMF_PRONE) && !Flag(PMF_DUCKED));
	Hold(200, 0, 0, -127, BUTTON_ADS | BUTTON_PRONE);
	CHECK(!Flag(PMF_PRONE) && !Flag(PMF_DUCKED));

	Spawn();
	ledge = CONTENTS_HMG_CROUCH;
	Hold(200, 0, 0, 0, BUTTON_ADS);
	CHECK(Deployed() && !Flag(PMF_PRONE) && Flag(PMF_DUCKED));
}

static void LimitsTheAim(void) {
	Spawn();
	yaw = 10;
	Hold(100, 0, 0, 0, BUTTON_ADS);
	yaw = 100;
	pitch = 80;
	Hold(100, 0, 0, 0, BUTTON_ADS);
	CHECK(fabs(AngleSubtract(ps.viewangles[YAW], 65)) < 0.1f);
	CHECK(fabs(ps.viewangles[PITCH] - 45) < 0.1f);
	// turning back answers at once
	yaw = 90;
	Hold(100, 0, 0, 0, BUTTON_ADS);
	CHECK(fabs(AngleSubtract(ps.viewangles[YAW], 55)) < 0.1f);
}

static void FiresOnlyOnceSetDown(void) {
	weaponDef_t def;

	memset(&def, 0, sizeof(def));
	strcpy(def.weaponClass, "rifle");
	CHECK(BG_WeaponReady(&def, qfalse, 0));
	strcpy(def.weaponClass, "lmg");
	CHECK(!BG_WeaponReady(&def, qfalse, 1));
	CHECK(!BG_WeaponReady(&def, qtrue, 0.5f));
	CHECK(BG_WeaponReady(&def, qtrue, 0.99f));
}

static void ReadsTheDeployFields(void) {
	weaponDef_t def;

	Stub_SetFile("weapons/mp/test_mp", "WEAPONFILE\\lmgDeployAnim\\up\\lmgDeployedAnim\\idle"
		"\\lmgBreakdownAnim\\down\\deploySound\\set\\breakdownSound\\lift");
	CHECK(BG_ParseWeaponDef("test_mp", &def));
	CHECK(!strcmp(def.anims.lmgDeployAnim, "up"));
	CHECK(!strcmp(def.anims.lmgDeployedAnim, "idle"));
	CHECK(!strcmp(def.anims.lmgBreakdownAnim, "down"));
	CHECK(!strcmp(def.deploySound, "set"));
	CHECK(!strcmp(def.breakdownSound, "lift"));
}

int main(void) {
	AimingDeploysProne();
	HoldsStillWhileDeployed();
	OnlyAnLmgDeploys();
	PromptsAtAMount();
	NeedsTheGround();
	MountsStandingAndCrouched();
	LimitsTheAim();
	FiresOnlyOnceSetDown();
	ReadsTheDeployFields();
	return TEST_RESULT();
}
