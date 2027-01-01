// Walking into a bank too steep to stand on. Retail UO 1.51 holds the player
// still at its foot: no climbing, no bobbing, no footsteps.
#include "q_shared.h"
#include "bg_public.h"
#include "test.h"

// A convex brush: the inside is where dot(normal, p) < dist for every side
typedef struct { vec3_t n; float d; } side_t;
static side_t floorBrush[6], bank[6];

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

int main(void) {
	ASteepBankStopsThePlayerDead();
	ASlantedPushStaysAtTheFoot();
	ALowSteepLipIsStillSteppedOver();
	AWalkableSlopeIsStillClimbed();
	return TEST_RESULT();
}
