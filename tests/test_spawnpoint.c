// A spawn point is put on the ground, as retail UO 1.51 placeSpawnpoint() does
#include "q_shared.h"
#include "g_spawnpoint.h"
#include "surfaceflags.h"
#include "test.h"

static float ground;	// top of the terrain, solid only to what comes down on it
static float ceiling;	// underside of a solid block
static float block;		// top of that block

// Like CoD terrain: a box that starts inside it is reported solid but falls on through
static void Sweep(trace_t *tr, float z, float to, float height) {
	memset(tr, 0, sizeof(*tr));
	tr->fraction = 1.0f;
	tr->entityNum = 1023;
	if (z < ground && z + height > ground)
		tr->startsolid = qtrue;
	if (z < block && z + height > ceiling) {
		tr->startsolid = tr->allsolid = qtrue;
		tr->fraction = 0;
		return;
	}
	if (to < z && z >= ground && to < ground) {
		tr->fraction = (z - ground - 0.125f) / (z - to);
		tr->entityNum = 1022;
	}
	if (to > z && z + height <= ceiling && to + height > ceiling) {
		tr->fraction = (ceiling - 0.125f - (z + height)) / (to - z);
		tr->entityNum = 1022;
	}
}

void trap_Trace(trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask) {
	(void)passEntityNum;
	(void)contentMask;
	CHECK(mins[0] == -15 && mins[1] == -15 && mins[2] == 0);
	CHECK(maxs[0] == 15 && maxs[1] == 15 && maxs[2] == 72);
	Sweep(tr, start[2], end[2], maxs[2]);
	VectorCopy(start, tr->endpos);
	tr->endpos[2] = start[2] + tr->fraction * (end[2] - start[2]);
}

static float Place(float z, qboolean *ok) {
	vec3_t origin = { 100, 200, 0 };
	int groundEnt = -1;

	origin[2] = z;
	*ok = G_PlaceSpawnpoint(origin, 5, 1, &groundEnt);
	CHECK(origin[0] == 100 && origin[1] == 200);
	CHECK(groundEnt == 1022 || !*ok);
	return origin[2];
}

int main(void) {
	qboolean ok;
	float z;

	ground = 0, ceiling = 100000, block = 100000;
	// a little inside the terrain: lifted onto it, not left to fall under the map
	z = Place(-6, &ok);
	CHECK(ok && z > 0 && z < 0.5f);
	// in the air: dropped
	z = Place(50, &ok);
	CHECK(ok && z > 0 && z < 0.5f);
	// indoors: stays under the ceiling
	ceiling = 100, block = 120;
	z = Place(10, &ok);
	CHECK(ok && z > 0 && z < 0.5f);
	// inside a solid block: reported
	ceiling = 20, block = 400;
	Place(50, &ok);
	CHECK(!ok);
	return TEST_RESULT();
}
