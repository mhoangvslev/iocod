// Moving, or not, while on a machine gun
#include <math.h>
#include "q_shared.h"
#include "bg_public.h"
#include "bg_turret.h"
#include "bg_vehicle_seat.h"
#include "test.h"

static void Trace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask) {
	(void)start;
	(void)mins;
	(void)maxs;
	(void)passEntityNum;
	(void)contentMask;
	memset(tr, 0, sizeof(*tr));
	tr->fraction = 1.0f;
	VectorCopy(end, tr->endpos);
}

static int PointContents(const vec3_t point, int passEntityNum) {
	(void)point;
	(void)passEntityNum;
	return 0;
}

static playerState_t ps;
static int now;
static int yaw, pitch;

static void Spawn(turretStance_t stance) {
	static const turretArcs_t arcs = { 55, 45, 40, 25 };

	memset(&ps, 0, sizeof(ps));
	ps.origin[0] = 100;
	ps.origin[2] = 30;
	ps.speed = 190;
	ps.gravity = 800;
	ps.viewheight = DEFAULT_VIEWHEIGHT;
	ps.stats[STAT_HEALTH] = ps.stats[STAT_MAX_HEALTH] = 100;
	ps.groundEntityNum = ENTITYNUM_WORLD;
	now = 10000;
	ps.commandTime = now;
	yaw = pitch = 0;
	BG_TurretMount(&ps, 200, stance, 170, &arcs);
}

static void Hold(int msec, int forward, int up, int buttons) {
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
		pm.cmd.rightmove = forward;
		pm.cmd.upmove = up;
		pm.cmd.buttons = buttons;
		pm.cmd.angles[YAW] = ANGLE2SHORT(yaw);
		pm.cmd.angles[PITCH] = ANGLE2SHORT(pitch);
		Pmove(&pm);
	}
}

static qboolean Near(float a, float b) {
	return fabs(AngleSubtract(a, b)) < 0.1f;
}

int main(void) {
	Spawn(TURRET_STAND);
	CHECK(BG_TurretEntity(&ps) == 200);
	CHECK(BG_TurretStance(&ps) == TURRET_STAND);

	// neither walking, jumping, crouching nor gravity moves the gunner
	yaw = 170;
	Hold(500, 127, 127, BUTTON_SPRINT);
	CHECK(ps.origin[0] == 100 && ps.origin[1] == 0 && ps.origin[2] == 30);
	CHECK(VectorLength(ps.velocity) == 0);
	CHECK(!(ps.pm_flags & (PMF_DUCKED | PMF_PRONE)));
	Hold(500, 0, -127, BUTTON_CROUCH);
	CHECK(!(ps.pm_flags & (PMF_DUCKED | PMF_PRONE)));

	// the view stops at the gun's arcs: 170 - 45 to 170 + 55, across the wrap
	yaw = 260;
	pitch = 60;
	Hold(100, 0, 0, 0);
	CHECK(Near(ps.viewangles[YAW], -135) && Near(ps.viewangles[PITCH], 25));
	// and turns back at once, with nothing stored up past the stop
	yaw -= 10;
	Hold(100, 0, 0, 0);
	CHECK(Near(ps.viewangles[YAW], -145));
	yaw = 0;
	pitch = -80;
	Hold(100, 0, 0, 0);
	CHECK(Near(ps.viewangles[PITCH], -40));

	// the gun decides the stance
	Spawn(TURRET_CROUCH);
	Hold(500, 0, 127, BUTTON_STAND);
	CHECK((ps.pm_flags & PMF_DUCKED) && !(ps.pm_flags & PMF_PRONE));
	Spawn(TURRET_PRONE);
	Hold(500, 0, 127, BUTTON_STAND);
	CHECK(ps.pm_flags & PMF_PRONE);

	// a jeep's passenger keeps their weapon, and sees and shoots from sitting
	Spawn(TURRET_STAND);
	BG_TurretSetSeat(&ps, SEAT_PASSENGER);
	CHECK(BG_TurretHandsFree(&ps));
	Hold(500, 127, 127, 0);
	CHECK(ps.origin[0] == 100 && ps.origin[2] == 30);
	CHECK(ps.viewheight == 32);
	BG_TurretSetSeat(&ps, SEAT_GUNNER);
	CHECK(!BG_TurretHandsFree(&ps));
	Spawn(TURRET_STAND);
	CHECK(!BG_TurretHandsFree(&ps));	// a map's gun takes both hands

	// off it, the player moves again
	Spawn(TURRET_STAND);
	BG_TurretDismount(&ps);
	CHECK(!BG_TurretEntity(&ps));
	CHECK(BG_TurretHandsFree(&ps));
	Hold(200, 127, 0, 0);
	CHECK(ps.origin[0] != 100 || ps.origin[1] != 0);

	return TEST_RESULT();
}
