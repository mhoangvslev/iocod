// A weapon pickup placed in the air falls to the floor, unless it is suspended
#include "q_shared.h"
#include "g_spawnpoint.h"
#include "test.h"

static float ground;	// the floor under the pickup
static qboolean solid;	// everywhere

void trap_Trace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask) {
	(void)passEntityNum;
	(void)contentMask;
	// a small box: the pickup's use box would catch on the wall beside it
	CHECK(mins && maxs && maxs[0] <= 8);
	CHECK(start[0] == end[0] && start[1] == end[1] && end[2] < start[2]);
	memset(tr, 0, sizeof(*tr));
	tr->fraction = 1.0f;
	tr->startsolid = solid;
	if (!solid && start[2] >= ground && end[2] < ground)
		tr->fraction = (start[2] - ground) / (start[2] - end[2]);
	VectorCopy(start, tr->endpos);
	tr->endpos[2] = start[2] + tr->fraction * (end[2] - start[2]);
}

static float Drop(float z, int spawnflags) {
	vec3_t origin = { -384, 7142, 0 };

	origin[2] = z;
	G_DropPlacedWeapon(origin, spawnflags, 5, 1);
	CHECK(origin[0] == -384 && origin[1] == 7142);
	return origin[2];
}

int main(void) {
	ground = 16;
	CHECK(fabs(Drop(63, 0) - 16) < 0.5f);	// the satchels on the mp_foy wall
	CHECK(Drop(63, 1) == 63);		// suspended
	solid = qtrue;
	CHECK(Drop(63, 0) == 63);		// stuck in something: stays
	solid = qfalse;
	ground = -1000000;
	CHECK(Drop(63, 0) == 63);		// nothing below
	return TEST_RESULT();
}
