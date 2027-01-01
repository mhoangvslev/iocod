// Walking into a bank too steep to stand on. Retail UO 1.51 holds the player
// still at its foot: no climbing, no bobbing, no footsteps.
#include "q_shared.h"
#include "bg_public.h"
#include "test.h"

// A convex brush: the inside is where dot(normal, p) < dist for every side
typedef struct { vec3_t n; float d; } side_t;
static side_t floorBrush[6], bank[6], secondBank[6];

static void Box(side_t *s, float x0, float x1, float z0, float z1) {
	int i;
	memset(s, 0, 6 * sizeof(*s));
	for (i = 0; i < 3; i++) { s[i * 2].n[i] = 1; s[i * 2 + 1].n[i] = -1; }
	s[0].d = x1; s[1].d = -x0; s[2].d = 4096; s[3].d = 4096; s[4].d = z1; s[5].d = -z0;
}

static void Clip(trace_t *tr, const side_t *s, const vec3_t start, const vec3_t mins,
		const vec3_t maxs, const vec3_t end) {
	float enter = -1.0f, leave = 1.0f;
	qboolean startOut = qfalse;
	const vec3_t *n = NULL;
	int i, j;

	for (i = 0; i < 6; i++) {
		float dist = s[i].d, d1, d2, f;
		for (j = 0; j < 3; j++)
			dist -= s[i].n[j] * (s[i].n[j] < 0 ? maxs[j] : mins[j]);
		d1 = DotProduct(start, s[i].n) - dist;
		d2 = DotProduct(end, s[i].n) - dist;
		if (d1 > 0)
			startOut = qtrue;
		if (d1 > 0 && (d2 >= 0.125f || d2 >= d1))
			return;
		if (d1 <= 0 && d2 <= 0)
			continue;
		if (d1 > d2) {
			f = (d1 - 0.125f) / (d1 - d2);
			if (f < 0) f = 0;
			if (f > enter) { enter = f; n = &s[i].n; }
		} else {
			f = (d1 + 0.125f) / (d1 - d2);
			if (f < leave) leave = f;
		}
	}
	if (!startOut) {
		tr->startsolid = tr->allsolid = qtrue;
		tr->fraction = 0;
	} else if (n && enter < leave && enter < tr->fraction) {
		tr->fraction = enter;
		VectorCopy((*n), tr->plane.normal);
		tr->entityNum = ENTITYNUM_WORLD;
	}
}

static void Trace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask) {
	int j;
	(void)passEntityNum;
	(void)contentMask;
	memset(tr, 0, sizeof(*tr));
	tr->fraction = 1.0f;
	Clip(tr, floorBrush, start, mins, maxs, end);
	Clip(tr, bank, start, mins, maxs, end);
	Clip(tr, secondBank, start, mins, maxs, end);
	for (j = 0; j < 3; j++)
		tr->endpos[j] = start[j] + tr->fraction * (end[j] - start[j]);
}

static int PointContents(const vec3_t point, int passEntityNum) {
	(void)point;
	(void)passEntityNum;
	return 0;
}

static playerState_t ps;
static float minZ, maxZ;
static int footsteps, falls;

// A bank rising from x = 64 at the given angle, walked into for 3 s.
// The height and the events of the last second are kept.
static void Walk(float degrees, float height, float yaw, int msec) {
	pmove_t pm;
	int i, seq;
	float s = (float)sin(DEG2RAD(degrees)), c = (float)cos(DEG2RAD(degrees));

	Box(floorBrush, -4096, 4096, -64, 0);
	Box(bank, 64, 4096, -64, height);
	Box(secondBank, 8192, 8193, -64, height);
	VectorSet(bank[1].n, -s, 0, c);
	bank[1].d = -s * 64;

	memset(&ps, 0, sizeof(ps));
	VectorSet(ps.origin, 0, 0, 0.125f);
	ps.speed = 190;
	ps.gravity = 800;
	ps.stats[STAT_HEALTH] = ps.stats[STAT_MAX_HEALTH] = 100;
	ps.groundEntityNum = ENTITYNUM_WORLD;
	ps.delta_angles[YAW] = ANGLE2SHORT(yaw);
	memset(&pm, 0, sizeof(pm));
	pm.ps = &ps;
	pm.trace = Trace;
	pm.pointcontents = PointContents;
	pm.tracemask = MASK_PLAYERSOLID;
	minZ = 99999;
	maxZ = -99999;
	footsteps = falls = 0;
	for (i = 1; i * msec <= 3000; i++) {
		seq = ps.eventSequence;
		pm.cmd.serverTime = i * msec;
		pm.cmd.forwardmove = 127;
		Pmove(&pm);
		if (i * msec <= 2000)
			continue;
		if (ps.origin[2] > maxZ) maxZ = ps.origin[2];
		if (ps.origin[2] < minZ) minZ = ps.origin[2];
		for (; seq < ps.eventSequence; seq++) {
			int event = ps.events[seq & (MAX_PS_EVENTS - 1)];

			if (event >= EV_FOOTSTEP && event <= EV_FOOTSTEP_METAL)
				footsteps++;
			if (event == EV_FALL_SHORT || event == EV_FALL_MEDIUM || event == EV_FALL_FAR)
				falls++;
		}
	}
}

static const int frameTimes[] = { 3, 8, 16, 33 };
#define NUM_TIMES (int)(sizeof(frameTimes) / sizeof(frameTimes[0]))

static void ASteepBankStopsThePlayerDead(void) {
	float angle;
	int i;

	for (angle = 50; angle <= 80; angle += 10) {
		for (i = 0; i < NUM_TIMES; i++) {
			Walk(angle, 48, 0, frameTimes[i]);
			CHECK(maxZ - minZ < 0.5f);
			CHECK(maxZ < 1.0f);
			CHECK(footsteps == 0);
			CHECK(falls == 0);
		}
	}
}

// Pushing at a slant slides along the foot of the bank without going up it
static void ASlantedPushStaysAtTheFoot(void) {
	float angle;
	int i;

	for (angle = 50; angle <= 80; angle += 10) {
		for (i = 0; i < NUM_TIMES; i++) {
			Walk(angle, 48, 30, frameTimes[i]);
			CHECK(maxZ < 1.0f);
			CHECK(falls == 0);
			CHECK(ps.origin[1] > 100);
		}
	}
}

// Only with long moves: short ones never got over such a lip (docs/movement.md)
static void ALowSteepLipIsStillSteppedOver(void) {
	Walk(60, 8, 0, 33);
	CHECK(ps.origin[0] > 200);
	CHECK(fabs(ps.origin[2] - 8) < 0.5f);
}

static void AWalkableSlopeIsStillClimbed(void) {
	int i;

	for (i = 0; i < NUM_TIMES; i++) {
		Walk(40, 48, 0, frameTimes[i]);
		CHECK(ps.origin[0] > 200);
		CHECK(fabs(ps.origin[2] - 48) < 0.5f);
	}
}

// A side of a brush, 8 units ahead of the player's box standing at the origin
static void Face(side_t *brush, float x, float y, float z) {
	Box(brush, -4096, 4096, -4096, 4096);
	VectorSet(brush[0].n, x, y, z);
	VectorNormalize(brush[0].n);
	brush[0].d = -8.0f - 15.0f * (fabsf(brush[0].n[0]) + fabsf(brush[0].n[1]));
}

// Two steep banks meeting in a corner on sloped ground, as in the mp_foy ditch.
// Resting against them must not count as leaving the ground: every landing
// makes a footstep sound.
static void ACornerOfSteepBanksKeepsThePlayerOnTheGround(void) {
	float yaw;
	int i, frame;

	for (yaw = 131; yaw <= 161; yaw += 15) {
		for (i = 0; i < NUM_TIMES; i++) {
			int msec = frameTimes[i], lifted = 0, steps = 0;
			pmove_t pm;

			Box(floorBrush, -4096, 4096, -4096, 4096);
			VectorSet(floorBrush[4].n, -0.198f, -0.060f, 0.978f);
			floorBrush[4].d = -15.0f * (0.198f + 0.060f);
			Face(bank, -0.225f, -0.933f, 0.280f);
			Face(secondBank, 0.771f, -0.546f, 0.329f);

			memset(&ps, 0, sizeof(ps));
			VectorSet(ps.origin, 0, 0, 0.5f);
			ps.speed = 190;
			ps.gravity = 800;
			ps.stats[STAT_HEALTH] = ps.stats[STAT_MAX_HEALTH] = 100;
			ps.groundEntityNum = ENTITYNUM_WORLD;
			ps.delta_angles[YAW] = ANGLE2SHORT(yaw);
			memset(&pm, 0, sizeof(pm));
			pm.ps = &ps;
			pm.trace = Trace;
			pm.pointcontents = PointContents;
			pm.tracemask = MASK_PLAYERSOLID;
			for (frame = 1; frame * msec <= 5000; frame++) {
				int seq = ps.eventSequence;

				pm.cmd.serverTime = frame * msec;
				pm.cmd.forwardmove = 127;
				Pmove(&pm);
				if (frame * msec <= 2000)
					continue;
				lifted += ps.groundEntityNum == ENTITYNUM_NONE;
				for (; seq < ps.eventSequence; seq++) {
					int event = ps.events[seq & (MAX_PS_EVENTS - 1)];

					if (event >= EV_FOOTSTEP && event <= EV_FOOTSTEP_METAL)
						steps++;
				}
			}
			CHECK(lifted == 0);
			CHECK(steps == 0);
		}
	}
}

// The floor of floorBrush, but no way to move along it
static void HeldTrace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask) {
	if (start[0] != end[0] || start[1] != end[1]) {
		memset(tr, 0, sizeof(*tr));
		tr->startsolid = tr->allsolid = qtrue;
		VectorCopy(start, tr->endpos);
		return;
	}
	Trace(tr, start, mins, maxs, end, passEntityNum, contentMask);
}

// Footsteps follow how far the player got, not the speed a blocked move left over
static void APlayerWhoGetsNowhereMakesNoFootsteps(void) {
	pmove_t pm;
	int frame, steps = 0;

	Box(floorBrush, -4096, 4096, -64, 0);
	Box(bank, 8192, 8193, -64, 0);
	Box(secondBank, 8192, 8193, -64, 0);
	memset(&ps, 0, sizeof(ps));
	VectorSet(ps.origin, 0, 0, 0.125f);
	ps.speed = 190;
	ps.gravity = 800;
	ps.stats[STAT_HEALTH] = ps.stats[STAT_MAX_HEALTH] = 100;
	ps.groundEntityNum = ENTITYNUM_WORLD;
	memset(&pm, 0, sizeof(pm));
	pm.ps = &ps;
	pm.trace = HeldTrace;
	pm.pointcontents = PointContents;
	pm.tracemask = MASK_PLAYERSOLID;
	for (frame = 1; frame <= 300; frame++) {
		int seq = ps.eventSequence;

		pm.cmd.serverTime = frame * 64;	// the server moves in steps this long
		pm.cmd.forwardmove = 127;
		Pmove(&pm);
		for (; seq < ps.eventSequence; seq++) {
			int event = ps.events[seq & (MAX_PS_EVENTS - 1)];

			if (event >= EV_FOOTSTEP && event <= EV_FOOTSTEP_METAL)
				steps++;
		}
	}
	CHECK(ps.origin[0] == 0);
	CHECK(steps == 0);
}

// One player alone, about to move
static void Spawn(pmove_t *pm, float z, int ground) {
	memset(&ps, 0, sizeof(ps));
	VectorSet(ps.origin, 0, 0, z);
	ps.speed = 190;
	ps.gravity = 800;
	ps.stats[STAT_HEALTH] = ps.stats[STAT_MAX_HEALTH] = 100;
	ps.groundEntityNum = ground;
	memset(pm, 0, sizeof(*pm));
	pm->ps = &ps;
	pm->trace = Trace;
	pm->pointcontents = PointContents;
	pm->tracemask = MASK_PLAYERSOLID;
}

// Retail UO 1.51 steps in the air only during a jump or up a ladder
static void APlayerInTheAirDoesNotStepUp(void) {
	pmove_t pm;

	Box(floorBrush, -4096, 4096, -128, -64);
	Box(bank, 16, 4096, -64, 10);
	Box(secondBank, 8192, 8193, -64, 0);
	Spawn(&pm, 0.5f, ENTITYNUM_NONE);
	VectorSet(ps.velocity, 190, 0, 60);
	pm.cmd.serverTime = 16;
	pm.cmd.forwardmove = 127;
	Pmove(&pm);
	CHECK(ps.origin[2] < 3.0f);
	CHECK(ps.origin[0] < 1.5f);
}

// Nowhere to go forward, and a ledge 8 up under the place a step would reach
static void LedgeTrace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask) {
	(void)mins;
	(void)maxs;
	(void)passEntityNum;
	(void)contentMask;
	memset(tr, 0, sizeof(*tr));
	tr->fraction = 1.0f;
	tr->entityNum = ENTITYNUM_WORLD;
	if (start[0] != end[0] || start[1] != end[1]) {
		tr->fraction = 0;
		VectorSet(tr->plane.normal, -1, 0, 0);
	} else if (end[2] < start[2]) {
		float top = start[2] > 10 ? 8.125f : 0.125f;

		if (end[2] < top) {
			tr->fraction = (start[2] - top) / (start[2] - end[2]);
			VectorSet(tr->plane.normal, 0, 0, 1);
		}
	}
	VectorCopy(start, tr->endpos);
	tr->endpos[2] += tr->fraction * (end[2] - start[2]);
}

// A step is taken only when it gets the player further than sliding does
static void AStepThatGetsNoFurtherIsNotTaken(void) {
	pmove_t pm;

	Spawn(&pm, 0.125f, ENTITYNUM_WORLD);
	pm.trace = LedgeTrace;
	pm.cmd.serverTime = 16;
	pm.cmd.forwardmove = 127;
	Pmove(&pm);
	CHECK(ps.origin[2] < 1.0f);
}

// Falls from a height onto flat ground and returns the landing events
static void Drop(float height, int *footsteps, int *falls) {
	pmove_t pm;
	int frame;

	Box(floorBrush, -4096, 4096, -64, 0);
	Box(bank, 8192, 8193, -64, 0);
	Box(secondBank, 8192, 8193, -64, 0);
	Spawn(&pm, height + 0.125f, ENTITYNUM_NONE);
	*footsteps = *falls = 0;
	for (frame = 1; frame <= 100; frame++) {
		int seq = ps.eventSequence;

		pm.cmd.serverTime = frame * 8;
		Pmove(&pm);
		for (; seq < ps.eventSequence; seq++) {
			int event = ps.events[seq & (MAX_PS_EVENTS - 1)];

			*footsteps += event >= EV_FOOTSTEP && event <= EV_FOOTSTEP_METAL;
			*falls += event == EV_FALL_SHORT;
		}
	}
}

// Retail UO 1.51: silent up to 4 units, a footstep up to 12, then a landing
static void ALandingIsHeardOnlyAfterARealDrop(void) {
	int footsteps, falls;

	Drop(2, &footsteps, &falls);
	CHECK(footsteps == 0 && falls == 0);
	Drop(8, &footsteps, &falls);
	CHECK(footsteps == 1 && falls == 0);
	Drop(24, &footsteps, &falls);
	CHECK(footsteps == 0 && falls == 1);
}

int main(void) {
	APlayerInTheAirDoesNotStepUp();
	AStepThatGetsNoFurtherIsNotTaken();
	ALandingIsHeardOnlyAfterARealDrop();
	APlayerWhoGetsNowhereMakesNoFootsteps();
	ACornerOfSteepBanksKeepsThePlayerOnTheGround();
	ASteepBankStopsThePlayerDead();
	ASlantedPushStaysAtTheFoot();
	ALowSteepLipIsStillSteppedOver();
	AWalkableSlopeIsStillClimbed();
	return TEST_RESULT();
}
