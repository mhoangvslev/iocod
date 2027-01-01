// Walking on stairs, and the camera smoothing that goes with it, as retail UO 1.51 does them
#include "q_shared.h"
#include "bg_public.h"
#include "test.h"

#define NUM_BOXES 8

static vec3_t boxMins[NUM_BOXES], boxMaxs[NUM_BOXES];

// Six steps of 8 units. They go up towards +x, or down when dir is -1.
static void BuildStairs(int dir) {
	int i;

	for (i = 0; i < NUM_BOXES; i++) {
		VectorSet(boxMins[i], i ? i * 64.0f : -4096.0f, -4096, -4096);
		VectorSet(boxMaxs[i], i == NUM_BOXES - 1 ? 4096.0f : (i + 1) * 64.0f, 4096,
			dir * 8.0f * (i < 6 ? i : 6));
	}
}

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
static int stepsSeen, stepSum, firstStep;
static float speedAfterStep;

// Runs forward for a number of 8 msec frames from x = 32, collecting the step events
static void Walk(int dir, int frames) {
	pmove_t pm;
	int i, seq;

	BuildStairs(dir);
	memset(&ps, 0, sizeof(ps));
	VectorSet(ps.origin, 32, 0, 0.125f);
	ps.speed = 190;
	ps.gravity = 800;
	ps.stats[STAT_HEALTH] = ps.stats[STAT_MAX_HEALTH] = 100;
	ps.groundEntityNum = ENTITYNUM_WORLD;
	stepsSeen = stepSum = firstStep = 0;

	memset(&pm, 0, sizeof(pm));
	pm.ps = &ps;
	pm.trace = Trace;
	pm.pointcontents = PointContents;
	pm.tracemask = MASK_PLAYERSOLID;
	for (i = 1; i <= frames; i++) {
		seq = ps.eventSequence;
		pm.cmd.serverTime = i * 8;
		pm.cmd.forwardmove = 127;
		Pmove(&pm);
		for (; seq < ps.eventSequence; seq++) {
			int event = ps.events[seq & (MAX_PS_EVENTS - 1)];

			if (event == EV_STEP_VIEW) {
				int step = ps.eventParms[seq & (MAX_PS_EVENTS - 1)] - 128;

				if (!stepsSeen) {
					firstStep = step;
					speedAfterStep = (float)sqrt(ps.velocity[0] * ps.velocity[0] + ps.velocity[1] * ps.velocity[1]);
				}
				stepsSeen++;
				stepSum += step;
			}
		}
	}
}

static void WalkingDownRaisesAStepForEveryStair(void) {
	Walk(-1, 400);
	CHECK(ps.origin[2] < -40);
	CHECK(stepsSeen == 6);
	CHECK(firstStep == -8);
	CHECK(stepSum == -48);
}

static void WalkingUpRaisesAStepForEveryStair(void) {
	Walk(1, 500);
	CHECK(ps.origin[2] > 40);
	CHECK(stepsSeen == 6);
	CHECK(firstStep == 8);
	CHECK(stepSum == 48);
}

// An 8 unit step leaves 0.2 + 0.8 * (1 - 8 / 18) of the speed
static void AStairSlowsThePlayer(void) {
	Walk(1, 500);
	CHECK(fabs(speedAfterStep - 190 * 0.6444f) < 8);
}

static void FlatGroundRaisesNoStep(void) {
	Walk(0, 300);
	CHECK(ps.origin[0] > 300);
	CHECK(stepsSeen == 0);
}

static void CameraCatchesUpIn100Msec(void) {
	CHECK(fabs(BG_StepViewOffset(-8, 0) - 8) < 0.01f);
	CHECK(fabs(BG_StepViewOffset(-8, 50) - 4) < 0.01f);
	CHECK(BG_StepViewOffset(-8, 100) == 0);
	CHECK(fabs(BG_StepViewOffset(8, 50) + 4) < 0.01f);
}

static void ASecondStepAddsWhatIsLeftOfTheFirst(void) {
	CHECK(fabs(BG_StepViewAdd(-8, 50, -8) + 11.6f) < 0.01f);
	CHECK(BG_StepViewAdd(-8, 100, -8) == -8);
	CHECK(BG_StepViewAdd(20, 0, 18) == 24);
	CHECK(BG_StepViewAdd(-16, 0, -16) == -16);
}

int main(void) {
	WalkingDownRaisesAStepForEveryStair();
	WalkingUpRaisesAStepForEveryStair();
	AStairSlowsThePlayer();
	FlatGroundRaisesNoStep();
	CameraCatchesUpIn100Msec();
	ASecondStepAddsWhatIsLeftOfTheFirst();
	return TEST_RESULT();
}
