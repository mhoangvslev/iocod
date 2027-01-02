// Climbing a ladder makes step sounds. Retail UO 1.51 (game 0x2000B960) moves
// the walk cycle by the climbing speed while the player is on a ladder and off
// the ground, and steps on metal unless the ladder's surface has a type.
#include "q_shared.h"
#include "bg_public.h"
#include "test.h"

#define LADDER_X 64.0f

static int surfaceType;	// of the ladder

// a ladder filling x >= LADDER_X, with no floor under it
static void Trace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask) {
	float edge = LADDER_X - maxs[0], f;
	int j;

	(void)mins;
	(void)passEntityNum;
	(void)contentMask;
	memset(tr, 0, sizeof(*tr));
	tr->fraction = 1.0f;
	if (end[0] > edge && start[0] <= edge) {
		f = (edge - start[0]) / (end[0] - start[0]);
		tr->fraction = f;
		VectorSet(tr->plane.normal, -1, 0, 0);
		tr->surfaceFlags = SURF_LADDER | (surfaceType << 20);
		tr->entityNum = ENTITYNUM_WORLD;
	}
	for (j = 0; j < 3; j++)
		tr->endpos[j] = start[j] + tr->fraction * (end[j] - start[j]);
}

static int PointContents(const vec3_t point, int passEntityNum) {
	(void)point;
	(void)passEntityNum;
	return 0;
}

static int steps, lastParm;

// Holds forward for 3 s facing the ladder, looking up or down by pitch degrees
static void Climb(float pitch, int forward, int buttons) {
	static playerState_t ps;
	pmove_t pm;
	int i, seq;

	memset(&ps, 0, sizeof(ps));
	VectorSet(ps.origin, LADDER_X - 20, 0, 500);
	ps.speed = 190;
	ps.gravity = 800;
	ps.stats[STAT_HEALTH] = ps.stats[STAT_MAX_HEALTH] = 100;
	ps.groundEntityNum = ENTITYNUM_NONE;
	ps.delta_angles[PITCH] = ANGLE2SHORT(pitch);
	memset(&pm, 0, sizeof(pm));
	pm.ps = &ps;
	pm.trace = Trace;
	pm.pointcontents = PointContents;
	pm.tracemask = MASK_PLAYERSOLID;
	steps = 0;
	lastParm = -1;
	for (i = 1; i * 8 <= 3000; i++) {
		seq = ps.eventSequence;
		pm.cmd.serverTime = 1000 + i * 8;
		pm.cmd.forwardmove = forward;
		pm.cmd.buttons = buttons;
		Pmove(&pm);
		for (; seq < ps.eventSequence; seq++) {
			if (ps.events[seq & (MAX_PS_EVENTS - 1)] == EV_FOOTSTEP_METAL) {
				steps++;
				lastParm = ps.eventParms[seq & (MAX_PS_EVENTS - 1)];
			}
		}
	}
	CHECK(ps.pm_flags & PMF_ON_LADDER);
}

int main(void) {
	int up;

	Climb(-60, 127, 0);
	up = steps;
	CHECK(up >= 3);
	CHECK(lastParm == 13);	// metal, as the ladder has no type

	Climb(60, 127, 0);
	CHECK(steps >= 3);

	// hanging still is silent
	Climb(0, 0, 0);
	CHECK(steps == 0);

	// a ladder with a type sounds like it
	surfaceType = 21;	// wood
	Climb(-60, 127, 0);
	CHECK(lastParm == 21);

	return TEST_RESULT();
}
