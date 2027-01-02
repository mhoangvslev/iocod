// Footstep aliases by surface
#include "../code/cgame/cg_stepsound.h"
#include "bg_public.h"
#include "test.h"

int main(void) {
	vec3_t origin = { 10, 20, 100 }, mins, maxs, end;
	char name[64];

	CG_StepAlias(name, sizeof(name), "step_run", 19 << 20);
	CHECK(!strcmp(name, "step_run_snow"));
	// other surface flags do not matter
	CG_StepAlias(name, sizeof(name), "land", (1 << 20) | 0x2001);
	CHECK(!strcmp(name, "land_bark"));
	// the stock alias files spell it this way
	CG_StepAlias(name, sizeof(name), "step_run", 22 << 20);
	CHECK(!strcmp(name, "step_run_asphault"));
	// no type, or one that does not exist
	CG_StepAlias(name, sizeof(name), "step_run", 0);
	CHECK(!strcmp(name, "step_run_dirt"));
	CG_StepAlias(name, sizeof(name), "step_run", 31 << 20);
	CHECK(!strcmp(name, "step_run_dirt"));

	// how a step is taken: lying down first, then walking, sprinting, running
	CHECK(!strcmp(CG_StepKind(qfalse, qfalse, qfalse), "run"));
	CHECK(!strcmp(CG_StepKind(qfalse, qfalse, qtrue), "sprint"));
	CHECK(!strcmp(CG_StepKind(qfalse, qtrue, qfalse), "walk"));
	CHECK(!strcmp(CG_StepKind(qtrue, qtrue, qfalse), "prone"));

	// the origin is at the feet: a box reaching below it starts inside the
	// ground and finds no surface
	CG_GroundProbe(origin, mins, maxs, end);
	CHECK(mins[2] == 0);
	CHECK(maxs[2] > mins[2]);
	CHECK(end[0] == 10 && end[1] == 20 && end[2] < 100);

	CHECK(CG_BlastAlias(name, sizeof(name), WP_GRENADE_LAUNCHER, 0));
	CHECK(!strcmp(name, "grenade_explode_default"));
	CHECK(CG_BlastAlias(name, sizeof(name), WP_ROCKET_LAUNCHER, 0));
	CHECK(!strcmp(name, "rocket_explode_default"));
	// bullets end in the same events
	CHECK(!CG_BlastAlias(name, sizeof(name), WP_MACHINEGUN, 0));
	// a smoke grenade pops with its own sound, sent by the server
	CHECK(!CG_BlastAlias(name, sizeof(name), WP_GRENADE_LAUNCHER, 1));
	return TEST_RESULT();
}
