// Steps on a ladder. Retail UO 1.51 makes one every 27 units climbed, or every
// 14 when walking, and names the surface of the ladder.
#include "q_shared.h"
#include "bg_public.h"
#include "test.h"

// a ladder filling x >= WALL
#define WALL 23.0f
#define WOOD 21
#define METAL 13

static int ladderFlags;

static void Trace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask) {
	float d1 = start[0] + maxs[0] - WALL, d2 = end[0] + maxs[0] - WALL;
	int j;

	(void)mins;
	(void)passEntityNum;
	(void)contentMask;
	memset(tr, 0, sizeof(*tr));
	tr->fraction = 1.0f;
	if (d1 <= 0.001f && d2 > 0) {
		tr->fraction = d1 < -0.125f ? (d1 + 0.125f) / (d1 - d2) : 0;
		VectorSet(tr->plane.normal, -1, 0, 0);
		tr->surfaceFlags = ladderFlags;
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

static int steps, surface;
static float climbed;

// 4 s on the ladder, looking up or down it
static void Climb(float pitch, int buttons, int flags) {
	playerState_t ps;
	pmove_t pm;
	float from = 0;
	int i, seq;

	ladderFlags = SURF_LADDER | flags;
	memset(&ps, 0, sizeof(ps));
	VectorSet(ps.origin, 7.875f, 0, 1000);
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
	steps = surface = 0;
	for (i = 1; i <= 500; i++) {
		seq = ps.eventSequence;
		pm.cmd.serverTime = i * 8;
		// a gentle push walks
		pm.cmd.forwardmove = (buttons & BUTTON_WALKING) ? 64 : 127;
		pm.cmd.buttons = buttons;
		Pmove(&pm);
		// once up to speed
		if (i == 125)
			from = ps.origin[2];
		if (i <= 125)
			continue;
		for (; seq < ps.eventSequence; seq++) {
			if (ps.events[seq & (MAX_PS_EVENTS - 1)] == EV_FOOTSTEP) {
				steps++;
				surface = ps.eventParms[seq & (MAX_PS_EVENTS - 1)];
			}
		}
	}
	climbed = (float)fabs(ps.origin[2] - from);
}

static qboolean OnePer(float units) {
	// retail drops the fraction of the cycle each move, which at 8 ms moves is
	// up to a sixth of it
	return climbed > 3 * units && fabs(steps - climbed / units) <= climbed / units / 6 + 1;
}

int main(void) {
	Climb(-60, 0, WOOD << 20);
	CHECK(OnePer(27.1f));
	CHECK(surface == WOOD);

	Climb(60, 0, WOOD << 20);
	CHECK(OnePer(27.1f));

	Climb(-60, BUTTON_WALKING, WOOD << 20);
	CHECK(OnePer(13.9f));

	// a ladder with no surface of its own is metal
	Climb(-60, 0, 0);
	CHECK(surface == METAL);
	return TEST_RESULT();
}
