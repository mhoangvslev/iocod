// Maps leave vehicles hanging over the ground; they start resting on it
#include "q_shared.h"
#include "g_spawnpoint.h"
#include "test.h"

static float ground;	// solid below this height, to what comes down on it
static qboolean solid;	// everywhere

void trap_Trace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask) {
	(void)passEntityNum;
	(void)contentMask;
	CHECK(!mins && !maxs);
	CHECK(start[0] == end[0] && start[1] == end[1] && end[2] < start[2]);
	memset(tr, 0, sizeof(*tr));
	tr->fraction = 1.0f;
	tr->startsolid = solid;
	if (!solid && start[2] >= ground && end[2] < ground)
		tr->fraction = (start[2] - ground) / (start[2] - end[2]);
	VectorCopy(start, tr->endpos);
	tr->endpos[2] = start[2] + tr->fraction * (end[2] - start[2]);
}

static float Drop(float z) {
	vec3_t origin = { 100, 200, 0 };

	origin[2] = z;
	G_DropVehicle(origin, 5, 1);
	CHECK(origin[0] == 100 && origin[1] == 200);
	return origin[2];
}

int main(void) {
	ground = 40;
	CHECK(fabs(Drop(271) - 40) < 0.5f);	// hanging
	CHECK(fabs(Drop(34) - 40) < 0.5f);	// a little sunk: lifted
	CHECK(fabs(Drop(-20) - 40) < 0.5f);	// deeper, as a mp_foy flak gun is
	solid = qtrue;
	CHECK(Drop(271) == 271);		// nowhere to go
	solid = qfalse;
	ground = -1000000;
	CHECK(Drop(271) == 271);		// nothing below
	return TEST_RESULT();
}
