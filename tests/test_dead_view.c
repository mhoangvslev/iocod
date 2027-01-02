// Where a dead player's eyes are, as read from the retail game modules
#include <math.h>
#include "q_shared.h"
#include "bg_public.h"
#include "test.h"

static float floorZ;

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
	return 0;
}

static playerState_t ps;
static int now;

static void Spawn(void) {
	memset(&ps, 0, sizeof(ps));
	floorZ = 0;
	ps.origin[2] = 0.125f;
	ps.viewheight = DEFAULT_VIEWHEIGHT;
	ps.speed = 190;
	ps.gravity = 800;
	ps.stats[STAT_HEALTH] = ps.stats[STAT_MAX_HEALTH] = 100;
	ps.groundEntityNum = ENTITYNUM_WORLD;
	now = 10000;
	ps.commandTime = now;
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
		Pmove(&pm);
	}
}

// the camera behind a body starts from here, so it must stay above the floor
// the body lies on
static void DeadEyesAreAboveTheFeet(void) {
	Spawn();
	Hold(100, 0, 0, 0, 0);
	CHECK(ps.viewheight == DEFAULT_VIEWHEIGHT);
	ps.pm_type = PM_DEAD;
	ps.stats[STAT_HEALTH] = 0;
	Hold(100, 0, 0, 0, 0);
	CHECK(ps.viewheight == 8);
}

int main(void) {
	DeadEyesAreAboveTheFeet();
	return TEST_RESULT();
}
