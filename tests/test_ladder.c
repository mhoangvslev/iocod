// Climbing ladders as retail UO 1.51 does (PM_CheckLadderMove, PM_LadderMove)
#include "q_shared.h"
#include "bg_public.h"
#include "surfaceflags.h"
#include "test.h"

#define NUM_BOXES 2

// a floor at z 0 and a ladder wall facing -x from x 32
static vec3_t boxMins[NUM_BOXES] = { { -4096, -4096, -64 }, { 32, -4096, 0 } };
static vec3_t boxMaxs[NUM_BOXES] = { { 4096, 4096, 0 }, { 96, 4096, 512 } };

// Sweeps the player's box against the boxes of the world
static void Trace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask) {
	int i, j;

	(void)passEntityNum;
	(void)contentMask;
	memset(tr, 0, sizeof(*tr));
	tr->fraction = 1.0f;
	for (i = 0; i < NUM_BOXES; i++) {
		float enter = -1.0f, leave = 1.0f;
		vec3_t normal = {0, 0, 0};
		qboolean hit = qtrue, inside = qtrue;

		for (j = 0; j < 3; j++) {
			float lo = boxMins[i][j] - maxs[j], hi = boxMaxs[i][j] - mins[j];
			float d = end[j] - start[j], t0, t1;

			if (start[j] <= lo || start[j] >= hi)
				inside = qfalse;
			if (d == 0) {
				if (start[j] <= lo || start[j] >= hi)
					hit = qfalse;
				continue;
			}
			// stop a little short of the surface, as the engine does
			t0 = ((d > 0 ? lo - 0.125f : hi + 0.125f) - start[j]) / d;
			t1 = ((d > 0 ? hi : lo) - start[j]) / d;
			if (t0 > enter) {
				enter = t0;
				VectorClear(normal);
				normal[j] = d > 0 ? -1.0f : 1.0f;
			}
			if (t1 < leave)
				leave = t1;
		}
		if (inside) {
			tr->startsolid = tr->allsolid = qtrue;
			tr->fraction = 0;
		} else if (hit && enter < leave && enter > -0.5f && leave > 0 && enter < tr->fraction) {
			tr->fraction = enter < 0 ? 0 : enter;
			VectorCopy(normal, tr->plane.normal);
			tr->surfaceFlags = i == 1 ? SURF_LADDER : 0;
			tr->entityNum = ENTITYNUM_WORLD;
		}
	}
	for (j = 0; j < 3; j++)
		tr->endpos[j] = start[j] + tr->fraction * (end[j] - start[j]);
}

static int PointContents(const vec3_t point, int passEntityNum) {
	(void)point;
	(void)passEntityNum;
	return 0;
}

static playerState_t ps;
static pmove_t pm;
static int now;

// Stands the player against the ladder's foot, or hangs them on it at height z
static void Place(float z) {
	memset(&ps, 0, sizeof(ps));
	VectorSet(ps.origin, 16.5f, 0, z ? z : 0.125f);
	ps.speed = 190;
	ps.gravity = 800;
	ps.stats[STAT_HEALTH] = ps.stats[STAT_MAX_HEALTH] = 100;
	ps.groundEntityNum = z ? ENTITYNUM_NONE : ENTITYNUM_WORLD;
	memset(&pm, 0, sizeof(pm));
	pm.ps = &ps;
	pm.trace = Trace;
	pm.pointcontents = PointContents;
	pm.tracemask = MASK_PLAYERSOLID;
	now = 1000;
	ps.commandTime = now;
}

#define ON_LADDER (ps.pm_flags & PMF_ON_LADDER)

static void Move(int msec, int forward, int up, float pitch, float yaw) {
	int end = now + msec;

	while (now < end) {
		now += 8;
		pm.cmd.serverTime = now;
		pm.cmd.forwardmove = forward;
		pm.cmd.upmove = up;
		pm.cmd.angles[PITCH] = ANGLE2SHORT(pitch);
		pm.cmd.angles[YAW] = ANGLE2SHORT(yaw);
		Pmove(&pm);
		if (getenv("LAD") && now % 48 == 0) printf("%d on %d z %.3f x %.3f vel %.1f %.1f %.1f g %d\n", now, ON_LADDER != 0, ps.origin[2], ps.origin[0], ps.velocity[0], ps.velocity[1], ps.velocity[2], ps.groundEntityNum);
	}
}

#define ON_LADDER (ps.pm_flags & PMF_ON_LADDER)

static void TheViewSteersTheClimbWhileAKeyIsHeld(void) {
	float z;

	Place(100);
	Move(500, 127, 0, -30, 0);	// looking up
	CHECK(ON_LADDER && ps.origin[2] > 130);
	z = ps.origin[2];
	Move(500, 127, 0, 60, 0);	// looking down
	CHECK(ON_LADDER && ps.origin[2] < z - 25);
	Move(500, 0, 0, -30, 0);	// no key: hang
	z = ps.origin[2];
	Move(500, 0, 0, 60, 0);
	CHECK(ON_LADDER && fabs(ps.origin[2] - z) < 1);
}

static void OnTheGroundItTakesForward(void) {
	Place(0);
	Move(200, 0, 0, 0, 0);
	CHECK(!ON_LADDER);
	Move(500, 127, 0, -30, 0);
	CHECK(ON_LADDER && ps.origin[2] > 30);
}

static void LookingAwayKeepsTheLadder(void) {
	Place(100);
	Move(100, 127, 0, 0, 0);
	Move(300, 0, 0, 0, 95);
	CHECK(ON_LADDER);
	// but the view turns no further than 100 degrees from the ladder
	Move(100, 0, 0, 0, 170);
	CHECK(fabs(ps.viewangles[YAW] - 100) < 1);
	Move(100, 0, 0, 0, 160);	// turning back answers at once
	CHECK(ps.viewangles[YAW] < 91);
}

static void JumpingOffThrowsAwayFromTheLadder(void) {
	Place(100);
	Move(100, 0, 0, 0, 0);
	Move(8, 0, 127, 0, 0);
	CHECK(!ON_LADDER);
	CHECK(ps.velocity[0] < -110);
	CHECK(ps.velocity[2] > 175 && ps.velocity[2] < 190);
}

static void ProneDoesNotGrab(void) {
	Place(0);
	ps.pm_flags |= PMF_PRONE;
	Move(300, 127, 0, -30, 0);
	CHECK(!ON_LADDER);
}

int main(void) {
	TheViewSteersTheClimbWhileAKeyIsHeld();
	OnTheGroundItTakesForward();
	LookingAwayKeepsTheLadder();
	JumpingOffThrowsAwayFromTheLadder();
	ProneDoesNotGrab();
	return TEST_RESULT();
}
