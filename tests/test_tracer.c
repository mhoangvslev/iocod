// Bullet tracers and the whiz of a bullet passing, with retail UO 1.51's rules
#include "../code/cgame/cg_tracer.h"
#include "test.h"

static vec3_t muzzle = { 0, 0, 0 }, end = { 1000, 0, 0 };

static void AStreakFliesFromTheMuzzle(void) {
	vec3_t from, to;

	CHECK(CG_TracerSegment(muzzle, end, 160, 4500, 0, from, to));
	CHECK(fabs(from[0]) < 0.1f && fabs(to[0] - 160) < 0.1f);
	CHECK(CG_TracerSegment(muzzle, end, 160, 4500, 100, from, to));
	CHECK(fabs(from[0] - 450) < 0.1f && fabs(to[0] - 610) < 0.1f);
	// gone once its tail is a length short of the impact
	CHECK(!CG_TracerSegment(muzzle, end, 160, 4500, 190, from, to));
}

static void AShotShorterThanTheStreakHasNone(void) {
	vec3_t from, to, near = { 150, 0, 0 };

	CHECK(!CG_TracerSegment(muzzle, near, 160, 4500, 0, from, to));
}

// a flesh hit draws a still streak somewhere along the shot instead
static void AFleshHitDrawsAStillStreak(void) {
	vec3_t from, to, near = { 90, 0, 0 };

	CHECK(CG_FleshStreak(muzzle, end, 160, 0.5f, from, to));
	CHECK(fabs(from[0] - 420) < 0.1f && fabs(to[0] - 580) < 0.1f);
	CHECK(CG_FleshStreak(muzzle, end, 160, 1.0f, from, to));
	CHECK(to[0] <= 1000.1f);
	CHECK(!CG_FleshStreak(muzzle, near, 160, 0.5f, from, to));
}

static void WhizOnlyForSomeoneTheBulletPasses(void) {
	vec3_t at, passed = { 500, 100, 0 }, far = { 500, 150, 0 };
	vec3_t shooter = { 10, 0, 0 }, hit = { 960, 0, 0 };

	CHECK(CG_Whizby(muzzle, end, passed, at));
	CHECK(fabs(at[0] - 484) < 0.1f && fabs(at[1]) < 0.1f);
	CHECK(!CG_Whizby(muzzle, end, far, at));
	// not the shooter, nor whoever stands where it lands
	CHECK(!CG_Whizby(muzzle, end, shooter, at));
	CHECK(!CG_Whizby(muzzle, end, hit, at));
}

int main(void) {
	AStreakFliesFromTheMuzzle();
	AShotShorterThanTheStreakHasNone();
	AFleshHitDrawsAStillStreak();
	WhizOnlyForSomeoneTheBulletPasses();
	return TEST_RESULT();
}
