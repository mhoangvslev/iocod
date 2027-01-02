// How the eyes move between stances: retail UO 1.51's curves (game 0x2000A830)
#include "q_shared.h"
#include "bg_public.h"
#include "test.h"

#define STAND 0
#define CROUCH 1
#define PRONE 2

static int state, height;

// ms of moves of msec each toward a stance
static int Move(int stance, int ms, int msec) {
	for (; ms >= msec; ms -= msec)
		height = BG_ViewHeightStep(&state, height, stance, msec);
	return height;
}

static void From(int h) {
	state = 0;
	height = h;
}

static void CrouchingTakes200(void) {
	From(60);
	CHECK(Move(CROUCH, 80, 8) == 54);	// fast in the middle
	CHECK(Move(CROUCH, 112, 8) == 40);
	CHECK(Move(CROUCH, 8, 8) == 40);
	CHECK(Move(STAND, 200, 8) == 60);
}

// going prone dips and comes back up before the end
static void ProneTakes400WithABounce(void) {
	From(40);
	CHECK(Move(PRONE, 200, 8) == 15);
	CHECK(Move(PRONE, 80, 8) == 18);
	CHECK(Move(PRONE, 120, 8) == 11);
}

static void StandAndProneGoThroughCrouch(void) {
	From(60);
	CHECK(Move(PRONE, 200, 8) == 40);
	CHECK(Move(PRONE, 400, 8) == 11);
	CHECK(Move(STAND, 400, 8) == 40);
	CHECK(Move(STAND, 200, 8) == 60);
}

// changing one's mind carries on from the same share of the way back
static void ReversingMidWay(void) {
	From(60);
	CHECK(Move(CROUCH, 60, 4) == 56);
	CHECK(Move(STAND, 4, 4) == 56);
	CHECK(Move(STAND, 56, 4) == 60);
}

static void AnyFrameLengthArrivesAlike(void) {
	From(40);
	CHECK(Move(PRONE, 198, 33) == Move(PRONE, 0, 33));
	CHECK(Move(PRONE, 231, 33) == 11);
}

// a height that is no stance's, as after death, is not moved from
static void AnUnknownHeightSnaps(void) {
	From(0);
	CHECK(Move(STAND, 8, 8) == 60);
	CHECK(state == 0);
}

int main(void) {
	CrouchingTakes200();
	ProneTakes400WithABounce();
	StandAndProneGoThroughCrouch();
	ReversingMidWay();
	AnyFrameLengthArrivesAlike();
	AnUnknownHeightSnaps();
	return TEST_RESULT();
}
