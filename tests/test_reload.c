// Reloading, against the stock game's state machine
#include "q_shared.h"
#include "bg_reload_cod1.h"
#include "test.h"

static weaponDef_t def;
static reload_t reload;
static int clip, reserve;

static void Magazine(void) {
	memset(&def, 0, sizeof(def));
	memset(&reload, 0, sizeof(reload));
	strcpy(def.weaponType, "bullet");
	def.clipSize = 8;
	def.reloadTime = 2.0f;
	def.reloadEmptyTime = 3.0f;
	def.reloadAddTime = 1.5f;
	clip = 3;
	reserve = 20;
}

// a bolt action fed one round at a time
static void SingleRounds(void) {
	Magazine();
	def.segmentedReload = 1;
	def.reloadAmmoAdd = 1;
	def.reloadStartTime = 0.5f;
	def.reloadTime = 0.6f;
	def.reloadEmptyTime = 0.6f;
	def.reloadAddTime = 0.2f;
	def.reloadEndTime = 0.4f;
	def.clipSize = 5;
}

static int Step(int msec, qboolean want, qboolean interrupt) {
	return BG_ReloadStep(&def, &reload, &clip, &reserve, msec, want, interrupt, qtrue);
}

// events seen while msec pass with nothing pressed
static int Run(int msec) {
	int events = 0;

	for (; msec > 0; msec -= 10) {
		events |= Step(10, qfalse, qfalse);
	}
	return events;
}

static void ReadsTheReloadValues(void) {
	Stub_SetFile("weapons/mp/test_mp", "WEAPONFILE\\segmentedReload\\1\\reloadAmmoAdd\\1"
		"\\reloadStartAdd\\2\\noPartialReload\\1");
	CHECK(BG_ParseWeaponDef("test_mp", &def));
	CHECK(def.segmentedReload == 1);
	CHECK(def.reloadAmmoAdd == 1);
	CHECK(def.reloadStartAdd == 2);
	CHECK(def.noPartialReload == 1);
}

static void PutsTheMagazineInAtTheAddTime(void) {
	Magazine();
	CHECK(Step(10, qtrue, qfalse) == RELOAD_EV_LOOP);
	CHECK(!(Run(1490) & RELOAD_EV_ADD) && clip == 3);
	CHECK(Step(10, qfalse, qfalse) == RELOAD_EV_ADD);
	CHECK(clip == 8 && reserve == 15);
	CHECK(!(Run(490) & RELOAD_EV_DONE));
	CHECK(Step(10, qfalse, qfalse) == RELOAD_EV_DONE);
	CHECK(reload.state == RELOAD_NONE);
}

// an empty magazine takes longer, but the rounds go in at the same point
static void ReloadsAnEmptyMagazineByItself(void) {
	Magazine();
	clip = 0;
	CHECK(Step(10, qfalse, qfalse) == RELOAD_EV_LOOP);
	CHECK(Run(1500) == RELOAD_EV_ADD && clip == 8);
	CHECK(!(Run(1490) & RELOAD_EV_DONE));
	CHECK(Step(10, qfalse, qfalse) == RELOAD_EV_DONE);
}

static void WaitsForAReadyWeaponAndRoomForRounds(void) {
	Magazine();
	CHECK(!BG_ReloadStep(&def, &reload, &clip, &reserve, 10, qtrue, qfalse, qfalse));
	clip = 8;
	CHECK(!Step(10, qtrue, qfalse));
	clip = 3;
	reserve = 0;
	CHECK(!Step(10, qtrue, qfalse));
	reserve = 20;
	def.noPartialReload = 1;
	CHECK(!Step(10, qtrue, qfalse));
	clip = 0;
	CHECK(Step(10, qtrue, qfalse));
}

static void FeedsSingleRoundsUntilFull(void) {
	SingleRounds();
	CHECK(Step(10, qtrue, qfalse) == RELOAD_EV_START);
	CHECK(Run(500) == RELOAD_EV_LOOP && clip == 3);
	CHECK(Run(200) == RELOAD_EV_ADD && clip == 4);
	CHECK(Run(400) == RELOAD_EV_LOOP);
	CHECK(Run(600) == (RELOAD_EV_ADD | RELOAD_EV_END) && clip == 5);
	CHECK(Run(400) == RELOAD_EV_DONE);
	CHECK(reserve == 18);
}

static void AShotInterruptsAfterTheRoundInHand(void) {
	SingleRounds();
	clip = 1;
	Step(10, qtrue, qfalse);
	Run(500);
	Step(10, qfalse, qtrue);
	CHECK(reload.state == RELOAD_LOOP_LAST);
	CHECK(Run(590) == (RELOAD_EV_ADD | RELOAD_EV_END) && clip == 2);
	CHECK(Run(400) == RELOAD_EV_DONE);
}

// stripper clips: some rounds go in while getting ready
static void CanAddRoundsAtTheStart(void) {
	SingleRounds();
	def.reloadStartAdd = 2;
	def.reloadStartAddTime = 0.3f;
	clip = 0;
	Step(10, qfalse, qfalse);
	CHECK(Run(300) == RELOAD_EV_ADD && clip == 2);
}

int main(void) {
	ReadsTheReloadValues();
	PutsTheMagazineInAtTheAddTime();
	ReloadsAnEmptyMagazineByItself();
	WaitsForAReadyWeaponAndRoomForRounds();
	FeedsSingleRoundsUntilFull();
	AShotInterruptsAfterTheRoundInHand();
	CanAddRoundsAtTheStart();
	return TEST_RESULT();
}
