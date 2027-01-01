// moveTo and rotateTo: where a script entity is on its way, and when it has arrived
#include "g_scr_mover.h"
#include "test.h"

static qboolean Near(float a, float b) {
	return fabs(a - b) < 0.01f;
}

static void TestFraction(void) {
	CHECK(G_MoveFraction(0, 1000, 0, 0) == 0);
	CHECK(Near(G_MoveFraction(250, 1000, 0, 0), 0.25f));
	CHECK(G_MoveFraction(2000, 1000, 0, 0) == 1);

	// 1 s speeding up, 2 s steady, 1 s slowing down: the steady speed is a third of the way a second
	CHECK(Near(G_MoveFraction(1000, 4000, 1000, 1000), 1.0f / 6));
	CHECK(Near(G_MoveFraction(2000, 4000, 1000, 1000), 0.5f));
	CHECK(Near(G_MoveFraction(3000, 4000, 1000, 1000), 5.0f / 6));
	CHECK(Near(G_MoveFraction(500, 4000, 1000, 1000), 1.0f / 24));
}

static void TestMoveTo(void) {
	const vec3_t from = { 0, 10, 0 }, to = { 100, 10, -50 };
	gMove_t move;
	vec3_t at;

	G_MoveTo(&move, from, to, 2, 0, 0, 5000);
	CHECK(!G_MoveRun(&move, 6000, at));
	CHECK(Near(at[0], 50) && Near(at[1], 10) && Near(at[2], -25));
	CHECK(G_MoveRun(&move, 7050, at));
	CHECK(Near(at[0], 100) && Near(at[2], -50));
	CHECK(!move.active);
	CHECK(!G_MoveRun(&move, 7100, at));		// reported once

	// no time at all arrives on the next run
	G_MoveTo(&move, from, to, 0, 0, 0, 0);
	CHECK(G_MoveRun(&move, 0, at));
	CHECK(Near(at[0], 100));
}

static void TestGravity(void) {
	const vec3_t from = { 0, 0, 0 }, velocity = { 100, 0, 400 };
	gMove_t move;
	vec3_t at;

	G_MoveGravity(&move, from, velocity, 2, 0);
	CHECK(!G_MoveRun(&move, 1000, at));
	CHECK(Near(at[0], 100) && Near(at[2], 400 - 400));
	CHECK(G_MoveRun(&move, 2500, at));
	CHECK(Near(at[0], 200) && Near(at[2], 800 - 1600));
}

int main(void) {
	TestFraction();
	TestMoveTo();
	TestGravity();
	return TEST_RESULT();
}
