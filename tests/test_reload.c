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

/* a bolt cut short before the case is out is worked again, as stock does */
static void WorksACutBoltAgain(void) {
	weaponDef_t	def;
	bolt_t		bolt = { qfalse, qfalse };
	int			time;

	memset(&def, 0, sizeof(def));
	def.boltAction = 1;
	def.fireTime = 0.33f;
	def.rechamberTime = 1.0f;
	def.rechamberBoltTime = 0.4f;

	/* left alone: the case is out 0.4 s into the bolt */
	BG_BoltShot(&def, &bolt, 4);
	CHECK(bolt.unworked && bolt.working);
	time = 601;
	CHECK(!BG_BoltStep(&def, &bolt, &time, qtrue));
	CHECK(bolt.unworked);
	time = 600;
	BG_BoltStep(&def, &bolt, &time, qtrue);
	CHECK(!bolt.unworked && bolt.working);
	time = 0;
	BG_BoltStep(&def, &bolt, &time, qtrue);
	CHECK(!bolt.working);

	/* switched away before that: the timer is now the raise, which works nothing */
	BG_BoltShot(&def, &bolt, 4);
	bolt.working = qfalse;
	time = 300;
	CHECK(!BG_BoltStep(&def, &bolt, &time, qtrue));
	CHECK(bolt.unworked && !bolt.working);
	/* raised, and ready: the whole bolt again */
	time = 0;
	CHECK(!BG_BoltStep(&def, &bolt, &time, qfalse));
	CHECK(BG_BoltStep(&def, &bolt, &time, qtrue));
	CHECK(time == 1000 && bolt.working);

	/* nothing left to load after the last round */
	BG_BoltShot(&def, &bolt, 0);
	CHECK(!bolt.unworked && bolt.working);

	/* no bolt time: the case leaves as the bolt starts */
	def.rechamberBoltTime = 0;
	BG_BoltShot(&def, &bolt, 4);
	time = 1000;
	BG_BoltStep(&def, &bolt, &time, qtrue);
	CHECK(!bolt.unworked);

	def.boltAction = 0;
	BG_BoltShot(&def, &bolt, 4);
	CHECK(!bolt.unworked && !bolt.working);
}

/* the sights come down for a reload and back before it ends, as stock does */
static void SightsComeBackEarly(void) {
	Magazine();
	def.adsReloadTransTime = 0.6f;
	CHECK(BG_ReloadSightsUp(&def, &reload));
	Step(10, qtrue, qfalse);
	CHECK(!BG_ReloadSightsUp(&def, &reload));
	Run(1390);
	CHECK(!BG_ReloadSightsUp(&def, &reload));
	Run(10);
	CHECK(BG_ReloadSightsUp(&def, &reload));

	/* round by round: down through every round, back near the end of the last move */
	SingleRounds();
	def.adsReloadTransTime = 0.3f;
	Step(10, qtrue, qfalse);
	while (reload.state != RELOAD_END) {
		CHECK(!BG_ReloadSightsUp(&def, &reload));
		Step(10, qfalse, qfalse);
	}
	CHECK(!BG_ReloadSightsUp(&def, &reload));
	Run(100);
	CHECK(BG_ReloadSightsUp(&def, &reload));
}

int main(void) {
	SightsComeBackEarly();
	WorksACutBoltAgain();
	ReadsTheReloadValues();
	PutsTheMagazineInAtTheAddTime();
	ReloadsAnEmptyMagazineByItself();
	WaitsForAReadyWeaponAndRoomForRounds();
	FeedsSingleRoundsUntilFull();
	AShotInterruptsAfterTheRoundInHand();
	CanAddRoundsAtTheStart();
	return TEST_RESULT();
}
