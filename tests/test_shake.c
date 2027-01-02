// The view shaken by an effect, with the stock MG42's numbers
#include "q_shared.h"
#include "cg_shake.h"
#include "test.h"

static float Random(void) {
	return 1;
}

int main(void) {
	const vec3_t at = { 0, 0, 0 }, near = { 0, 0, 0 }, half = { 500, 0, 0 }, far = { 1000, 0, 0 };
	vec3_t origin, angles;
	float most = 0, halfMost = 0;
	int t;

	CHECK(!CG_ShakeView(near, 0, Random, origin, angles));

	// intensity 4 radius 1000: about 0.15 units and 0.7 degrees at its start
	CG_ShakeAdd(at, 4, 1000, 300, 1000);
	CHECK(CG_ShakeView(near, 1000, Random, origin, angles));
	CHECK(fabs(origin[0] - 0.16f) < 0.001f);
	for (t = 1000; t < 1300; t++) {
		CG_ShakeView(near, t, Random, origin, angles);
		most = MAX(most, fabs(angles[PITCH]));
		CG_ShakeView(half, t, Random, origin, angles);
		halfMost = MAX(halfMost, fabs(angles[PITCH]));
	}
	CHECK(most > 0.4f && most <= 0.72f);
	CHECK(halfMost < most * 0.51f && halfMost > 0);

	CHECK(!CG_ShakeView(far, 1000, Random, origin, angles));
	CHECK(!CG_ShakeView(near, 1300, Random, origin, angles));
	CG_ShakeClear();
	CHECK(!CG_ShakeView(near, 1000, Random, origin, angles));
	return TEST_RESULT();
}
