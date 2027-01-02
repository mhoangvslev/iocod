// An effect's Sound primitives: which alias, where and when
#include "q_shared.h"
#include "cg_fxsound.h"
#include "test.h"

static float Half(void) {
	return 0.5f;
}

int main(void) {
	static efxEffect_t e;
	static fxSounds_t sounds;
	const vec3_t at = { 1, 2, 3 };
	fxSound_t due;
	int i;

	CHECK(BG_ParseEfx("Sound\n{\n delay 2200\n sounds\n [\n  test_hiss\n ]\n}\n"
		"Sound\n{\n sounds\n [\n  test_bang\n ]\n}\n"
		"Sound\n{\n delay 10\n}\n", &e));

	FX_ClearSounds(&sounds);
	CHECK(!FX_NextSound(&sounds, 100000, &due));
	for (i = 0; i < e.numPrims; i++) {
		FX_QueueSound(&sounds, &e, &e.prims[i], at, 1000, Half);
	}
	// the one without a delay is due at once, the one without a name never
	CHECK(FX_NextSound(&sounds, 1000, &due));
	CHECK(!strcmp(due.alias, "test_bang"));
	CHECK(due.origin[0] == 1 && due.origin[2] == 3);
	CHECK(!FX_NextSound(&sounds, 3199, &due));
	CHECK(FX_NextSound(&sounds, 3200, &due));
	CHECK(!strcmp(due.alias, "test_hiss"));
	// each plays once
	CHECK(!FX_NextSound(&sounds, 100000, &due));

	// when full, the newest is left out
	for (i = 0; i < MAX_FX_SOUNDS + 5; i++) {
		FX_QueueSound(&sounds, &e, &e.prims[1], at, 0, Half);
	}
	for (i = 0; FX_NextSound(&sounds, 1, &due); i++) {
	}
	CHECK(i == MAX_FX_SOUNDS);
	return TEST_RESULT();
}
