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
	// what retail plays for each movement event
	{
		cgMoveSound_t s;
		#define SAME(a, b) ((b) ? (a) && !strcmp((a), (b) ? (b) : "") : !(a))
		#define MOVE(ev, sprint, parm, want1, want2, want3) \
			CHECK(CG_MoveSounds(&s, ev, sprint, parm)); \
			CHECK(SAME(s.surface, want1)); \
			CHECK(SAME(s.gear, want2)); \
			CHECK(SAME(s.extra, want3))

		MOVE(EV_FOOTSTEP, qfalse, 0, "step_run", "gear_rattle_run", NULL);
		MOVE(EV_FOOTSTEP, qtrue, 0, "step_sprint", "gear_rattle_sprint", NULL);
		MOVE(EV_FOOTSTEP_METAL, qfalse, 0, "step_run", "gear_rattle_run", NULL);
		// retail's jump sounds as a sprinting step
		MOVE(EV_JUMP, qfalse, 0, "step_sprint", "gear_rattle_sprint", NULL);
		MOVE(EV_FALL_SHORT, qfalse, 0, "land", NULL, NULL);
		// the parameter is the damage taken
		MOVE(EV_FALL_SHORT, qfalse, 5, "land", NULL, "land_damage");
		MOVE(EV_FALL_FAR, qfalse, 80, "land", NULL, "land_damage");
		MOVE(EV_WATER_TOUCH, qfalse, 0, NULL, NULL, "player_water_in");
		MOVE(EV_WATER_LEAVE, qfalse, 0, NULL, NULL, "player_water_out");
		// silent in retail
		MOVE(EV_WATER_UNDER, qfalse, 0, NULL, NULL, NULL);
		MOVE(EV_WATER_CLEAR, qfalse, 0, NULL, NULL, NULL);
		CHECK(!CG_MoveSounds(&s, EV_FIRE_WEAPON, qfalse, 0));
	}
	return TEST_RESULT();
}
