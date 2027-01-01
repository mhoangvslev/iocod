// United Offensive's sprint, with the numbers measured in retail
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

static float Speed(void) {
	return (float)sqrt(ps.velocity[0] * ps.velocity[0] + ps.velocity[1] * ps.velocity[1]);
}

static qboolean Sprinting(void) {
	return (ps.pm_flags & PMF_SPRINTING) ? qtrue : qfalse;
}

#define NEAR(a, b) (fabs((a) - (b)) <= 4)

static void SpeedIsRetails(void) {
	Spawn();
	Hold(1000, 127, 0, 0, 0);
	CHECK(NEAR(Speed(), 190));
	CHECK(!Sprinting());
	Hold(1000, 127, 0, 0, BUTTON_SPRINT);
	CHECK(Sprinting());
	CHECK(NEAR(Speed(), 304));

	Spawn();
	Hold(1000, -127, 0, 0, BUTTON_SPRINT);
	CHECK(NEAR(Speed(), 213));

	Spawn();
	Hold(1000, 0, 127, 0, BUTTON_SPRINT);
	CHECK(NEAR(Speed(), 243));
}

static void LastsThreeSeconds(void) {
	Spawn();
	Hold(2900, 127, 0, 0, BUTTON_SPRINT);
	CHECK(Sprinting());
	Hold(200, 127, 0, 0, BUTTON_SPRINT);
	CHECK(!Sprinting());
	Hold(1000, 127, 0, 0, BUTTON_SPRINT);
	CHECK(NEAR(Speed(), 190));
}

static void AHeldKeyRecoversNothing(void) {
	Spawn();
	Hold(4000, 127, 0, 0, BUTTON_SPRINT);
	Hold(8000, 127, 0, 0, BUTTON_SPRINT);
	CHECK(!Sprinting());
}

// 1 second of rest, then a seventh a second; more than a quarter is needed to start
static void RecoveryNeedsRest(void) {
	Spawn();
	Hold(4000, 127, 0, 0, BUTTON_SPRINT);
	Hold(1200, 127, 0, 0, 0);
	Hold(100, 127, 0, 0, BUTTON_SPRINT);
	CHECK(!Sprinting());

	Spawn();
	Hold(3008, 127, 0, 0, BUTTON_SPRINT);
	// about 1.75 s until the quarter is back, counted from the last sprinting frame
	Hold(2600, 127, 0, 0, 0);
	Hold(100, 127, 0, 0, BUTTON_SPRINT);
	CHECK(!Sprinting());
	Hold(400, 127, 0, 0, 0);
	Hold(100, 127, 0, 0, BUTTON_SPRINT);
	CHECK(Sprinting());
}

static void RestingFullyRefills(void) {
	Spawn();
	Hold(4000, 127, 0, 0, BUTTON_SPRINT);
	Hold(8200, 0, 0, 0, 0);
	CHECK(ps.sprintFatigue == 0);
}

static void StandingStillDrainsNothing(void) {
	Spawn();
	Hold(5000, 0, 0, 0, BUTTON_SPRINT);
	CHECK(!Sprinting());
	CHECK(ps.sprintFatigue == 0);
}

static void NotCrouchedProneOrAiming(void) {
	Spawn();
	ps.pm_flags |= PMF_PRONE;
	Hold(500, 127, 0, 0, BUTTON_SPRINT);
	CHECK(!Sprinting());

	Spawn();
	Hold(500, 127, 0, -127, BUTTON_SPRINT);
	CHECK(!Sprinting());

	// aiming interrupts a sprint, which resumes when the aim is let go
	Spawn();
	Hold(500, 127, 0, 0, BUTTON_SPRINT);
	Hold(200, 127, 0, 0, BUTTON_SPRINT | BUTTON_ADS);
	CHECK(!Sprinting());
	Hold(200, 127, 0, 0, BUTTON_SPRINT);
	CHECK(Sprinting());
	Hold(200, 64, 0, 0, BUTTON_SPRINT | BUTTON_WALKING);
	CHECK(!Sprinting());
}

static void StartsOnlyOnTheGround(void) {
	Spawn();
	ps.origin[2] = 500;
	ps.groundEntityNum = ENTITYNUM_NONE;
	Hold(100, 127, 0, 0, BUTTON_SPRINT);
	CHECK(!Sprinting());

	// a running sprint carries through a jump
	Spawn();
	Hold(500, 127, 0, 0, BUTTON_SPRINT);
	Hold(200, 127, 0, 127, BUTTON_SPRINT);
	CHECK(ps.origin[2] > 10);
	CHECK(Sprinting());
}

// +activate arrives as BUTTON_USE_HOLDABLE, and CoD has no holdable items:
// no event, which the client shows as "No item to use"
static void UseNamesNoItem(void) {
	int i;

	Spawn();
	Hold(100, 0, 0, 0, BUTTON_USE_HOLDABLE);
	for (i = 0; i < MAX_PS_EVENTS; i++)
		CHECK(ps.events[i] != EV_USE_ITEM0);
}

// Average time between footstep events over two seconds
static float StepInterval(int buttons) {
	pmove_t pm;
	int t, seq, first = 0, last = 0, steps = 0;

	Spawn();
	Hold(400, 127, 0, 0, buttons);
	memset(&pm, 0, sizeof(pm));
	pm.ps = &ps;
	pm.trace = Trace;
	pm.pointcontents = PointContents;
	pm.tracemask = MASK_PLAYERSOLID;
	for (t = 0; t < 2000; t += 8) {
		seq = ps.eventSequence;
		now += 8;
		pm.cmd.serverTime = now;
		pm.cmd.forwardmove = 127;
		pm.cmd.buttons = buttons;
		Pmove(&pm);
		for (; seq < ps.eventSequence; seq++) {
			if (ps.events[seq & (MAX_PS_EVENTS - 1)] == EV_FOOTSTEP) {
				if (!steps++)
					first = now;
				last = now;
			}
		}
	}
	return steps > 1 ? (float)(last - first) / (steps - 1) : 0;
}

// retail's sprinting stride is longer: the steps come no faster than running
static void SprintStepsKeepTheRunningPace(void) {
	float running = StepInterval(0);

	CHECK(running > 0);
	CHECK(fabs(StepInterval(BUTTON_SPRINT) - running) <= running * 0.05f);
}

int main(void) {
	UseNamesNoItem();
	SprintStepsKeepTheRunningPace();
	SpeedIsRetails();
	LastsThreeSeconds();
	AHeldKeyRecoversNothing();
	RecoveryNeedsRest();
	RestingFullyRefills();
	StandingStillDrainsNothing();
	NotCrouchedProneOrAiming();
	StartsOnlyOnTheGround();
	return TEST_RESULT();
}
