#include "q_shared.h"
#include "bg_weapon_cod1.h"
#include "cl_reloadsound.h"
#include "test.h"

// for the weapon file reader, linked in but not used here
void FS_FreeFile(void *buffer) {}

static int stopped, stoppedEnt, stoppedSfx;
static qboolean stoppedLocal;

void S_StopShapedSound(int entnum, int sfx, qboolean local) {
	stopped++;
	stoppedEnt = entnum;
	stoppedSfx = sfx;
	stoppedLocal = local;
}

static void CutsAnInterruptedReload(void) {
	stopped = 0;
	CL_ReloadSoundStarted(3, 7, qtrue);
	CL_ReloadSoundUpdate(3, qtrue, qfalse);
	CHECK(stopped == 0);
	CL_ReloadSoundUpdate(3, qfalse, qfalse);
	CHECK(stopped == 1 && stoppedEnt == 3 && stoppedSfx == 7 && stoppedLocal);
	CL_ReloadSoundUpdate(3, qfalse, qfalse);
	CHECK(stopped == 1);
}

static void LeavesAFinishedReloadToRingOut(void) {
	stopped = 0;
	CL_ReloadSoundStarted(3, 7, qtrue);
	CL_ReloadSoundUpdate(3, qfalse, qtrue);
	CL_ReloadSoundUpdate(3, qfalse, qfalse);
	CHECK(stopped == 0);
}

static void CutsAnotherPlayersReload(void) {
	int cuts[] = { WEAPON_ACT_SWITCH, WEAPON_ACT_MELEE, WEAPON_ACT_NONE };
	int i;

	for (i = 0; i < 3; i++) {
		stopped = 0;
		CL_ReloadSoundStarted(5, 9, qfalse);
		CL_ReloadSoundAct(4, cuts[i]);
		CL_ReloadSoundAct(5, WEAPON_ACT_FIRE);
		CHECK(stopped == 0);
		CL_ReloadSoundAct(5, cuts[i]);
		CHECK(stopped == 1 && stoppedEnt == 5 && stoppedSfx == 9 && !stoppedLocal);
	}
	stopped = 0;
	CL_ReloadSoundStarted(5, 9, qfalse);
	CL_ReloadSoundAct(5, WEAPON_ACT_RELOAD_END);
	CL_ReloadSoundAct(5, WEAPON_ACT_SWITCH);
	CHECK(stopped == 0);
}

static void PlaysTheBoltAfterTheShot(void) {
	vec3_t from = { 1, 2, 3 };
	boltSound_t b;

	CL_BoltSoundQueue(5, "bolt", from, 1000);
	CHECK(!CL_BoltSoundNext(999, &b));
	CHECK(CL_BoltSoundNext(1000, &b));
	CHECK(b.entnum == 5 && !strcmp(b.alias, "bolt") && !b.local && b.origin[2] == 3);
	CHECK(!CL_BoltSoundNext(2000, &b));

	CL_BoltSoundQueue(0, "bolt", NULL, 1000);
	CHECK(CL_BoltSoundNext(1500, &b) && b.local && b.entnum == 0);
}

static void DropsTheBoltWithTheWeapon(void) {
	boltSound_t b;

	// switched away before the bolt is worked
	CL_BoltSoundQueue(5, "bolt", NULL, 1000);
	CL_ReloadSoundAct(5, WEAPON_ACT_SWITCH);
	CHECK(!CL_BoltSoundNext(2000, &b));
	CL_BoltSoundQueue(5, "bolt", NULL, 1000);
	CL_ReloadSoundUpdate(5, qfalse, qfalse);
	CHECK(!CL_BoltSoundNext(2000, &b));
}

static void TimesTheBoltByTheWeaponFile(void) {
	static weaponDef_t d;

	d.boltAction = 1;
	d.fireTime = 0.33f;
	d.rechamberTime = 1.0f;
	CHECK(BG_WeaponBoltDelayMsec(&d) == -1);	// no sound to play
	strcpy(d.rechamberSound, "weap_bolt");
	CHECK(BG_WeaponBoltDelayMsec(&d) == 330);
	d.boltAction = 0;
	CHECK(BG_WeaponBoltDelayMsec(&d) == -1);
}

static void LoopsAMachineGunWhileItShoots(void) {
	vec3_t from = { 1, 2, 3 };
	loopFire_t l;

	CL_LoopFireShot(5, "mg_loop", "mg_cooldown", from, 1000);
	CHECK(CL_LoopFireFrame(5, 999, &l) == LOOPFIRE_PLAYING);
	CHECK(!strcmp(l.loop, "mg_loop") && l.origin[2] == 3);
	// the next shot holds it on
	CL_LoopFireShot(5, "mg_loop", "mg_cooldown", from, 1200);
	CHECK(CL_LoopFireFrame(5, 1100, &l) == LOOPFIRE_PLAYING);
	// no shot in time: it stops once, and the cool-down plays
	CHECK(CL_LoopFireFrame(5, 1200, &l) == LOOPFIRE_ENDED && !strcmp(l.stop, "mg_cooldown"));
	CHECK(CL_LoopFireFrame(5, 1300, &l) == LOOPFIRE_SILENT);
}

static void DropsTheLoopWithTheWeapon(void) {
	vec3_t from = { 0, 0, 0 };
	loopFire_t l;

	CL_LoopFireShot(5, "mg_loop", "mg_cooldown", from, 1000);
	CL_ReloadSoundAct(5, WEAPON_ACT_NONE);
	CHECK(CL_LoopFireFrame(5, 900, &l) == LOOPFIRE_SILENT);
}

int main(void) {
	CutsAnInterruptedReload();
	LeavesAFinishedReloadToRingOut();
	CutsAnotherPlayersReload();
	PlaysTheBoltAfterTheShot();
	DropsTheBoltWithTheWeapon();
	TimesTheBoltByTheWeaponFile();
	LoopsAMachineGunWhileItShoots();
	DropsTheLoopWithTheWeapon();
	return TEST_RESULT();
}
