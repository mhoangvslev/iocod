// CoD1 weapon definition files
#include "q_shared.h"
#include "bg_public.h"
#include "q_shared.h"
#include "bg_weapon_cod1.h"
#include "bg_reload_cod1.h"
#include "test.h"

static weaponDef_t weapon;

static void ReadsFields(void) {
	Stub_SetFile("weapons/mp/test_mp",
		"WEAPONFILE\\weaponType\\bullet\\damage\\45\\fireTime\\0.135"
		"\\gunModel\\viewmodel_test\\hudIcon\\\\clipSize\\30\\unknownKey\\1");
	CHECK(BG_ParseWeaponDef("test_mp", &weapon));
	CHECK(!strcmp(weapon.weaponType, "bullet"));
	CHECK(weapon.damage == 45);
	CHECK(weapon.fireTime == 0.135f);
	CHECK(!strcmp(weapon.gunModel, "viewmodel_test"));
	CHECK(weapon.hudIcon[0] == '\0');
	CHECK(weapon.clipSize == 30);
	CHECK(weapon.playerAnimType == -1);
}

static void RejectsAMissingFile(void) {
	Stub_SetFile("weapons/mp/test_mp", NULL);
	CHECK(!BG_ParseWeaponDef("test_mp", &weapon));
}

static void RejectsAFileWithoutTheHeader(void) {
	Stub_SetFile("weapons/mp/test_mp", "damage\\45");
	CHECK(!BG_ParseWeaponDef("test_mp", &weapon));
}

// as United Offensive's cgame does it: gone once the sights are half way up
static void FadesMoveOffsetsWhileAiming(void) {
	CHECK(BG_WeaponMoveOfsScale(0.0f) == 1.0f);
	CHECK(BG_WeaponMoveOfsScale(0.25f) == 0.5f);
	CHECK(BG_WeaponMoveOfsScale(0.5f) == 0.0f);
	CHECK(BG_WeaponMoveOfsScale(1.0f) == 0.0f);
}

static void ReadsSoundAliases(void) {
	Stub_SetFile("weapons/mp/test_mp", "WEAPONFILE\\fireSound\\weap_test_fire"
		"\\lastShotSound\\weap_test_last\\reloadSound\\weap_test_reload"
		"\\reloadEmptySound\\weap_test_empty\\raiseSound\\weap_raise\\rechamberSound\\weap_bolt"
		"\\putawaySound\\weap_away");
	CHECK(BG_ParseWeaponDef("test_mp", &weapon));
	CHECK(!strcmp(weapon.fireSound, "weap_test_fire"));
	CHECK(!strcmp(weapon.lastShotSound, "weap_test_last"));
	CHECK(!strcmp(weapon.reloadSound, "weap_test_reload"));
	CHECK(!strcmp(weapon.reloadEmptySound, "weap_test_empty"));
	CHECK(!strcmp(weapon.raiseSound, "weap_raise"));
	CHECK(!strcmp(weapon.rechamberSound, "weap_bolt"));
	CHECK(!strcmp(weapon.putawaySound, "weap_away"));
}

static void ReadsSemiAuto(void) {
	Stub_SetFile("weapons/mp/test_mp", "WEAPONFILE\\weaponClass\\rifle\\semiAuto\\1");
	CHECK(BG_ParseWeaponDef("test_mp", &weapon));
	CHECK(weapon.semiAuto == 1);
}

// shots fired in `frames` frames of `msec` with the trigger held all along
static int HeldShots(int semiAuto, float fireTime, int msec, int frames) {
	int i, shots = 0, weaponTime = 0;

	memset(&weapon, 0, sizeof(weapon));
	weapon.semiAuto = semiAuto;
	weapon.fireTime = fireTime;
	for (i = 0; i < frames; i++) {
		shots += BG_WeaponStep(&weapon, &weaponTime, msec, qtrue, qtrue);
	}
	return shots;
}

// the fire time counts down by the command's msec, not by server frames
static void FiresAnAutomaticAtItsFireTime(void) {
	CHECK(HeldShots(0, 0.07f, 10, 70) == 10);
	CHECK(HeldShots(0, 0.11f, 10, 110) == 10);
}

static void FiresASemiAutomaticOncePerPull(void) {
	int weaponTime = 0;

	CHECK(HeldShots(1, 0.135f, 10, 200) == 1);

	CHECK(!BG_WeaponStep(&weapon, &weaponTime, 10, qfalse, qtrue));
	CHECK(BG_WeaponStep(&weapon, &weaponTime, 10, qtrue, qtrue));
	// pulled again before the fire time is over and held: still nothing
	CHECK(!BG_WeaponStep(&weapon, &weaponTime, 50, qfalse, qtrue));
	CHECK(!BG_WeaponStep(&weapon, &weaponTime, 50, qtrue, qtrue));
	CHECK(!BG_WeaponStep(&weapon, &weaponTime, 100, qtrue, qtrue));
	CHECK(!BG_WeaponStep(&weapon, &weaponTime, 100, qtrue, qtrue));
	CHECK(!BG_WeaponStep(&weapon, &weaponTime, 10, qfalse, qtrue));
	CHECK(BG_WeaponStep(&weapon, &weaponTime, 10, qtrue, qtrue));
}

static void WaitsWhenTheWeaponCannotFire(void) {
	int weaponTime = 0;

	memset(&weapon, 0, sizeof(weapon));
	weapon.fireTime = 0.1f;
	CHECK(!BG_WeaponStep(&weapon, &weaponTime, 10, qtrue, qfalse));
	CHECK(weaponTime == 0);
}

// the Kar98k's numbers: the bolt is worked after the fire time, not during it
static void CyclesABoltActionAfterItsFireTime(void) {
	memset(&weapon, 0, sizeof(weapon));
	weapon.fireTime = 0.33f;
	weapon.rechamberTime = 1.0f;
	CHECK(BG_WeaponFireMsec(&weapon) == 330);
	weapon.boltAction = 1;
	CHECK(BG_WeaponFireMsec(&weapon) == 1330);
	CHECK(!BG_WeaponRechambering(&weapon, 1330));
	CHECK(BG_WeaponRechambering(&weapon, 1000));
	CHECK(BG_WeaponRechambering(&weapon, 10));
	CHECK(!BG_WeaponRechambering(&weapon, 0));
	weapon.boltAction = 0;
	CHECK(!BG_WeaponRechambering(&weapon, 10));
}

// a Panzerfaust's tube, or the last grenade, is gone once it is used
static void ThrowsAwayASpentClipOnlyWeapon(void) {
	memset(&weapon, 0, sizeof(weapon));
	CHECK(!BG_WeaponSpent(&weapon, 0, 0));
	weapon.clipOnly = 1;
	CHECK(BG_WeaponSpent(&weapon, 0, 0));
	CHECK(!BG_WeaponSpent(&weapon, 1, 0));
	CHECK(!BG_WeaponSpent(&weapon, 0, 1));
	// and it has no spare ammo to begin with: one Panzerfaust is one shot
	CHECK(BG_WeaponReserve(&weapon, 1) == 0);
	weapon.clipOnly = 0;
	CHECK(BG_WeaponReserve(&weapon, 60) == 60);
}

// the frag grenade's numbers
static void FragGrenade(void) {
	memset(&weapon, 0, sizeof(weapon));
	weapon.holdFireTime = 0.6f;
	weapon.fireDelay = 0.1f;
	weapon.fuseTime = 4.0f;
	weapon.cookOffHold = 1;
}

// run the grenade for msec in steps of 50, as commands arrive; returns the events
static int RunGrenade(grenade_t *g, int msec, qboolean held, qboolean toggled) {
	int events = 0;

	for (; msec > 0; msec -= 50) {
		events |= BG_GrenadeStep(&weapon, g, 50, held, toggled, qtrue);
		toggled = qfalse;
	}
	return events;
}

static void ThrowsAGrenadeWhenTheTriggerIsLetGo(void) {
	grenade_t g = { 0 };

	FragGrenade();
	CHECK(RunGrenade(&g, 50, qtrue, qfalse) == GRENADE_EV_PULL);
	// held for as long as the trigger is, and the fuse does not run
	CHECK(RunGrenade(&g, 10000, qtrue, qfalse) == 0);
	CHECK(RunGrenade(&g, 100, qfalse, qfalse) == 0);
	CHECK(RunGrenade(&g, 100, qfalse, qfalse) == GRENADE_EV_THROW);
	CHECK(g.fuse == 4000);
	CHECK(RunGrenade(&g, 500, qfalse, qfalse) == 0);
}

// a tap still pulls the pin all the way before the arm moves
static void PullsThePinBeforeThrowing(void) {
	grenade_t g = { 0 };

	FragGrenade();
	CHECK(RunGrenade(&g, 50, qtrue, qfalse) == GRENADE_EV_PULL);
	CHECK(RunGrenade(&g, 550, qfalse, qfalse) == 0);
	CHECK(RunGrenade(&g, 200, qfalse, qfalse) == GRENADE_EV_THROW);
}

// as United Offensive does it: the sights button lets the spoon go
static void CooksAGrenadeInTheHand(void) {
	grenade_t g = { 0 };

	FragGrenade();
	RunGrenade(&g, 1000, qtrue, qfalse);
	CHECK(RunGrenade(&g, 1000, qtrue, qtrue) == GRENADE_EV_COOK);
	CHECK(RunGrenade(&g, 200, qfalse, qfalse) == GRENADE_EV_THROW);
	CHECK(g.fuse < 3000 && g.fuse > 2700);
}

static void BlowsUpAGrenadeCookedTooLong(void) {
	grenade_t g = { 0 };

	FragGrenade();
	RunGrenade(&g, 1000, qtrue, qfalse);
	CHECK(RunGrenade(&g, 3950, qtrue, qtrue) == (GRENADE_EV_COOK | GRENADE_EV_COOKOFF));
	CHECK(g.fuse == 50);
	CHECK(g.state == GRENADE_READY);
}

// one weapon goes down before the next comes up
static void SwitchesInTheOldDropAndTheNewRaiseTime(void) {
	static weaponDef_t old;

	memset(&weapon, 0, sizeof(weapon));
	memset(&old, 0, sizeof(old));
	old.dropTime = 0.4f;
	weapon.raiseTime = 0.5f;
	CHECK(BG_WeaponSwitchMsec(&old, &weapon) == 900);
	CHECK(BG_WeaponSwitchMsec(NULL, &weapon) == 500);
}

// as United Offensive's cgame does it: only the last part of raising the sights
// zooms, and lowering them has a part of its own
static void ZoomsWithTheSights(void) {
	memset(&weapon, 0, sizeof(weapon));
	weapon.adsZoomFov = 40;
	weapon.adsZoomInFrac = 0.5f;
	weapon.adsZoomOutFrac = 0.25f;
	CHECK(BG_WeaponZoomFov(&weapon, 80, 0.0f, qtrue) == 80);
	CHECK(BG_WeaponZoomFov(&weapon, 80, 0.5f, qtrue) == 80);
	CHECK(BG_WeaponZoomFov(&weapon, 80, 0.75f, qtrue) == 60);
	CHECK(BG_WeaponZoomFov(&weapon, 80, 1.0f, qtrue) == 40);
	CHECK(BG_WeaponZoomFov(&weapon, 80, 0.875f, qfalse) == 60);
	CHECK(BG_WeaponZoomFov(&weapon, 80, 0.75f, qfalse) == 80);
	weapon.adsZoomFov = 0;
	CHECK(BG_WeaponZoomFov(&weapon, 80, 1.0f, qtrue) == 80);
}

static void RaisesAndLowersTheSightsInTheirOwnTimes(void) {
	memset(&weapon, 0, sizeof(weapon));
	weapon.adsTransInTime = 0.2f;
	weapon.adsTransOutTime = 0.4f;
	CHECK(BG_WeaponAdsStep(&weapon, 0.0f, 50, qtrue) == 0.25f);
	CHECK(BG_WeaponAdsStep(&weapon, 0.9f, 50, qtrue) == 1.0f);
	CHECK(BG_WeaponAdsStep(&weapon, 1.0f, 100, qfalse) == 0.75f);
	CHECK(BG_WeaponAdsStep(&weapon, 0.1f, 100, qfalse) == 0.0f);
}

// as United Offensive's PM_Weapon does it: once per press, the blow lands after
// meleeDelay and the weapon is busy for meleeTime
static void MeleesOncePerPressAfterTheDelay(void) {
	melee_t melee;
	int i, events = 0;

	memset(&weapon, 0, sizeof(weapon));
	memset(&melee, 0, sizeof(melee));
	weapon.meleeDamage = 150;
	weapon.meleeTime = 0.8f;
	weapon.meleeDelay = 0.2f;
	CHECK(BG_MeleeStep(&weapon, &melee, 10, qtrue) == MELEE_EV_START);
	for (i = 0; i < 19; i++) {
		events |= BG_MeleeStep(&weapon, &melee, 10, qtrue);
	}
	CHECK(!events);
	CHECK(BG_MeleeStep(&weapon, &melee, 10, qtrue) == MELEE_EV_HIT);
	CHECK(!BG_MeleeStep(&weapon, &melee, 100, qfalse));
	CHECK(!BG_MeleeStep(&weapon, &melee, 100, qtrue));	// still busy
	for (i = 0; i < 8; i++) {
		CHECK(!BG_MeleeStep(&weapon, &melee, 100, qtrue));	// still held
	}
	CHECK(melee.time == 0);
	CHECK(!BG_MeleeStep(&weapon, &melee, 10, qfalse));
	CHECK(BG_MeleeStep(&weapon, &melee, 10, qtrue) == MELEE_EV_START);
}

static void CannotMeleeWithoutMeleeDamage(void) {
	melee_t melee;

	memset(&weapon, 0, sizeof(weapon));
	memset(&melee, 0, sizeof(melee));
	CHECK(!BG_MeleeStep(&weapon, &melee, 10, qtrue));
}

// other players learn of one thing per command, the one they can see best
static void PicksWhatOtherPlayersSee(void) {
	CHECK(BG_WeaponAction(qfalse, 0, 0, 0, qfalse) == WEAPON_ACT_NONE);
	CHECK(BG_WeaponAction(qfalse, 0, 0, 0, qtrue) == WEAPON_ACT_FIRE);
	CHECK(BG_WeaponAction(qfalse, 0, 0, 3, qfalse) == WEAPON_ACT_RELOAD_START);
	CHECK(BG_WeaponAction(qfalse, 0, 3, 4, qfalse) == WEAPON_ACT_NONE);
	CHECK(BG_WeaponAction(qfalse, 0, 3, 0, qfalse) == WEAPON_ACT_RELOAD_END);
	CHECK(BG_WeaponAction(qfalse, MELEE_EV_START, 3, 0, qfalse) == WEAPON_ACT_MELEE);
	CHECK(BG_WeaponAction(qfalse, MELEE_EV_HIT, 0, 0, qfalse) == WEAPON_ACT_NONE);
	CHECK(BG_WeaponAction(qtrue, 0, 3, 0, qfalse) == WEAPON_ACT_SWITCH);
}

// measured from the stock UO game module: full to damageInnerRadius, then a
// straight line down to minDamagePercent at damageOuterRadius, truncated
static void DamageFallsOffWithRange(void) {
	memset(&weapon, 0, sizeof(weapon));
	weapon.damage = 70;
	weapon.minDamagePercent = 35;
	weapon.damageInnerRadius = 1500;
	weapon.damageOuterRadius = 5500;
	CHECK(BG_WeaponDamageAt(&weapon, 0) == 70);
	CHECK(BG_WeaponDamageAt(&weapon, 1500) == 70);
	CHECK(BG_WeaponDamageAt(&weapon, 3500) == 47);	// 67.5%
	CHECK(BG_WeaponDamageAt(&weapon, 5500) == 24);
	CHECK(BG_WeaponDamageAt(&weapon, 9000) == 24);
	weapon.damageInnerRadius = weapon.damageOuterRadius = 0;
	CHECK(BG_WeaponDamageAt(&weapon, 9000) == 70);
}

// measured from the stock UO game module: moveSpeedScale multiplies the speed,
// and is ignored when it is not above zero
static void WeaponWeightSlowsThePlayer(void) {
	memset(&weapon, 0, sizeof(weapon));
	CHECK(BG_WeaponSpeedScale(&weapon, qfalse) == 1.0f);
	weapon.moveSpeedScale = 0.9f;
	CHECK(BG_WeaponSpeedScale(&weapon, qfalse) == 0.9f);
	weapon.moveSpeedScale = 1.2f;
	CHECK(BG_WeaponSpeedScale(&weapon, qfalse) == 1.2f);
	// the weight of the weapon does not count while sprinting
	CHECK(BG_WeaponSpeedScale(&weapon, qtrue) == 1.0f);
}

// measured from the stock UO game module: a grenade leaves at projectileSpeed
// along the aim plus projectileSpeedUp, with the thrower's own speed along that
// line; the fuse is fuseTime, and the blast falls from inner to outer damage
static void ThrowsAndExplodesAsTheWeaponFileSays(void) {
	missile_t missile;
	vec3_t forward = { 1, 0, 0 };
	vec3_t still = { 0, 0, 0 };
	vec3_t back = { -100, 0, 0 };

	memset(&weapon, 0, sizeof(weapon));
	strcpy(weapon.weaponType, "grenade");
	weapon.projectileSpeed = 960;
	weapon.projectileSpeedUp = 120;
	weapon.fuseTime = 4;
	weapon.explosionRadius = 350;
	weapon.explosionInnerDamage = 120;
	weapon.explosionOuterDamage = 5;
	BG_WeaponMissile(&weapon, forward, still, &missile);
	CHECK(missile.velocity[0] == 960 && missile.velocity[2] == 120);
	CHECK(missile.fuseMsec == 4000);
	CHECK(missile.radius == 350 && missile.inner == 120 && missile.outer == 5);
	// running backwards takes away from the throw
	BG_WeaponMissile(&weapon, forward, back, &missile);
	CHECK(missile.velocity[0] < 870 && missile.velocity[0] > 860);
	// a rocket flies straight and does not take the shooter's speed
	strcpy(weapon.weaponType, "projectile");
	weapon.projectileSpeed = 2800;
	weapon.projectileSpeedUp = 0;
	weapon.fuseTime = 0;
	weapon.explosionRadius = 0;
	BG_WeaponMissile(&weapon, forward, back, &missile);
	CHECK(missile.velocity[0] == 2800 && missile.velocity[2] == 0);
	CHECK(missile.fuseMsec == 30000);
	CHECK(missile.inner == 0 && missile.outer == 0);	// no radius, no blast
}

// cgame picks what an explosion looks and sounds like by the event's weapon
static void NumbersGrenadesAndRocketsForTheClient(void) {
	CHECK(BG_MissileWeapon("grenade") == WP_GRENADE_LAUNCHER);
	CHECK(BG_MissileWeapon("projectile") == WP_ROCKET_LAUNCHER);
	CHECK(BG_MissileWeapon("rocket") == WP_ROCKET_LAUNCHER);
	CHECK(BG_MissileWeapon("bullet") == WP_NONE);
}

// retail's raise is weapon time, so a held trigger is used up when it ends
static void HoldsASemiAutomaticBroughtUpWithTheTriggerHeld(void) {
	weaponDef_t def = {0};
	int weaponTime = 0;

	def.semiAuto = 1;
	def.fireTime = 0.1f;
	BG_WeaponRaised(&def, &weaponTime, qtrue);
	CHECK(!BG_WeaponStep(&def, &weaponTime, 50, qtrue, qtrue));
	CHECK(!BG_WeaponStep(&def, &weaponTime, 50, qfalse, qtrue));
	CHECK(BG_WeaponStep(&def, &weaponTime, 50, qtrue, qtrue));

	def.semiAuto = 0;
	weaponTime = 0;
	BG_WeaponRaised(&def, &weaponTime, qtrue);
	CHECK(BG_WeaponStep(&def, &weaponTime, 50, qtrue, qtrue));
}

static void TestActionSound(void) {
	static weaponDef_t d;

	strcpy(d.fireSound, "weap_fire");
	strcpy(d.reloadSound, "weap_reload");
	strcpy(d.raiseSound, "weap_raise");
	CHECK(!strcmp(BG_WeaponActionSound(&d, WEAPON_ACT_FIRE), "weap_fire"));
	CHECK(!strcmp(BG_WeaponActionSound(&d, WEAPON_ACT_RELOAD_START), "weap_reload"));
	CHECK(!strcmp(BG_WeaponActionSound(&d, WEAPON_ACT_SWITCH), "weap_raise"));
	CHECK(!BG_WeaponActionSound(&d, WEAPON_ACT_RELOAD_END)[0]);
	CHECK(!BG_WeaponActionSound(&d, WEAPON_ACT_NONE)[0]);
}

// a spent launcher's fire animation throws the tube away; going back to the
// idle pose would put it in the hands again
static void KeepsTheShotPoseWithNothingLeftAndNoEmptyPose(void) {
	weaponDef_t def = {0};

	CHECK(BG_WeaponHoldsShotPose(&def, 0));
	CHECK(!BG_WeaponHoldsShotPose(&def, 1));
	Q_strncpyz(def.anims.emptyIdleAnim, "empty", sizeof(def.anims.emptyIdleAnim));
	CHECK(!BG_WeaponHoldsShotPose(&def, 0));
}

static void NamesItsExplosionEffect(void) {
	weaponDef_t def;

	Stub_SetFile("weapons/mp/test_mp", "WEAPONFILE\\projExplosionEffect\\fx/explosions/test.efx\\projExplosionType\\grenade");
	CHECK(BG_ParseWeaponDef("test_mp", &def));
	CHECK(!strcmp(def.projExplosionEffect, "fx/explosions/test.efx"));
	CHECK(!strcmp(def.projExplosionType, "grenade"));
}

// what a thrown grenade looks like in flight, and its own blast sound
static void NamesItsProjectile(void) {
	weaponDef_t def;

	Stub_SetFile("weapons/mp/test_mp", "WEAPONFILE\\projectileModel\\xmodel/test_nade"
		"\\projExplosionSound\\test_explode");
	CHECK(BG_ParseWeaponDef("test_mp", &def));
	CHECK(!strcmp(def.projectileModel, "xmodel/test_nade"));
	CHECK(!strcmp(def.projExplosionSound, "test_explode"));
}

// the MG34 has no single shot sound: a loop while it fires, then another
static void ReadsTheMachineGunSounds(void) {
	Stub_SetFile("weapons/mp/test_mp",
		"WEAPONFILE\\loopFireSound\\mg_loop\\stopFireSound\\mg_cooldown"
		"\\projectileSoundBlend1\\shell_whiz");
	CHECK(BG_ParseWeaponDef("test_mp", &weapon));
	CHECK(!strcmp(weapon.loopFireSound, "mg_loop"));
	CHECK(!strcmp(weapon.projectileSoundBlend1, "shell_whiz"));
	CHECK(!strcmp(weapon.stopFireSound, "mg_cooldown"));
}

static void LoopsTheFireSoundUntilTheFiringStops(void) {
	qboolean firing = qfalse;

	memset(&weapon, 0, sizeof(weapon));
	strcpy(weapon.loopFireSound, "mg_loop");
	CHECK(!BG_LoopFireStep(&weapon, &firing, qfalse, 0) && !firing);
	CHECK(!BG_LoopFireStep(&weapon, &firing, qtrue, 70) && firing);
	CHECK(!BG_LoopFireStep(&weapon, &firing, qfalse, 20) && firing);	// between shots
	CHECK(!BG_LoopFireStep(&weapon, &firing, qtrue, 70) && firing);
	CHECK(BG_LoopFireStep(&weapon, &firing, qfalse, 0) && !firing);	// it stops once
	CHECK(!BG_LoopFireStep(&weapon, &firing, qfalse, 0) && !firing);

	weapon.loopFireSound[0] = '\0';
	CHECK(!BG_LoopFireStep(&weapon, &firing, qtrue, 70) && !firing);
}

// the stock game's grenade keeps 0.4 of its speed, and rests under 20 units a
// second on ground no steeper than a normal of 0.7
static void BouncesAGrenadeAsTheStockGame(void) {
	vec3_t v = {300, 0, -400}, flat = {0, 0, 1}, steep = {0.8f, 0, 0.6f};
	vec3_t slow = {30, 0, -30}, faster = {60, 0, -30}, out;

	CHECK(!BG_GrenadeBounce(v, flat, out));
	CHECK(fabs(out[0] - 120) < 0.01f && fabs(out[2] - 160) < 0.01f);
	CHECK(BG_GrenadeBounce(slow, flat, out));		// 17 after the bounce
	CHECK(!BG_GrenadeBounce(faster, flat, out));	// 27
	CHECK(!BG_GrenadeBounce(slow, steep, out));		// it rolls on
}

// lowering the weapon, a melee or picking up a machine gun end a reload
static void InterruptsAReload(void) {
	static weaponDef_t d;

	CHECK(!BG_ReloadInterrupted(&d, qfalse, qfalse, qfalse));
	CHECK(BG_ReloadInterrupted(&d, qtrue, qfalse, qfalse));
	CHECK(BG_ReloadInterrupted(&d, qfalse, qtrue, qfalse));
	strcpy(d.weaponClass, "lmg");
	CHECK(BG_ReloadInterrupted(&d, qfalse, qfalse, qfalse));	// sights released
	CHECK(!BG_ReloadInterrupted(&d, qfalse, qfalse, qtrue));
}

static void ReadsAMapMachineGun(void) {
	Stub_SetFile("weapons/mp/test_mp", "WEAPONFILE\\weaponClass\\turret\\stance\\prone"
		"\\leftArc\\45\\rightArc\\55\\topArc\\20\\bottomArc\\25"
		"\\fireHeat\\0.02\\cooldownRate\\0.01\\useHintString\\CGAME_USEMG42");
	CHECK(BG_ParseWeaponDef("test_mp", &weapon));
	CHECK(!strcmp(weapon.stance, "prone"));
	CHECK(weapon.leftArc == 45 && weapon.rightArc == 55);
	CHECK(weapon.topArc == 20 && weapon.bottomArc == 25);
	CHECK(weapon.fireHeat == 0.02f && weapon.cooldownRate == 0.01f);
	CHECK(!strcmp(weapon.useHintString, "CGAME_USEMG42"));
}

// the stock client speeds a reload clip up or down to the weapon file's time
static void FitsTheClipToTheWeaponsTime(void) {
	// 121 frames at 30 a second is 4 s; the weapon reloads in 3
	CHECK(fabs(BG_WeaponAnimFrame(1.5f, 3.0f, 121, 30) - 60) < 0.01f);
	CHECK(fabs(BG_WeaponAnimFrame(3.0f, 3.0f, 121, 30) - 120) < 0.01f);
	CHECK(fabs(BG_WeaponAnimFrame(9.0f, 3.0f, 121, 30) - 120) < 0.01f);
	// no time in the file: the clip's own speed
	CHECK(fabs(BG_WeaponAnimFrame(1.5f, 0.0f, 121, 30) - 45) < 0.01f);
}

// the hip reticle shrinks away over the first or last part of the sights' travel
static void ShrinksTheReticle(void) {
	weaponDef_t def;

	memset(&def, 0, sizeof(def));
	def.adsCrosshairInFrac = 1.0f;
	def.adsCrosshairOutFrac = 0.2f;
	CHECK(fabs(BG_ReticleAdsFrac(&def, 0.25f, qtrue) - 0.25f) < 0.001f);
	CHECK(BG_ReticleAdsFrac(&def, 0.5f, qfalse) == 0.0f);
	CHECK(fabs(BG_ReticleAdsFrac(&def, 0.9f, qfalse) - 0.5f) < 0.001f);
	def.adsCrosshairInFrac = 0.0f;
	CHECK(BG_ReticleAdsFrac(&def, 0.9f, qtrue) == 0.0f);
	CHECK(BG_ReticleAdsFrac(&def, 1.0f, qtrue) == 1.0f);
}

// the icon between the two names of a kill message
static void IconsKills(void) {
	weaponDef_t def;
	qboolean wide;

	memset(&def, 0, sizeof(def));
	Q_strncpyz(def.killIcon, "gfx/hud/hud@death_kar98.tga", sizeof(def.killIcon));
	def.wideKillIcon = 1;

	// a shot shows the weapon
	CHECK(!strcmp(BG_KillIcon(&def, "MOD_RIFLE_BULLET", &wide), "gfx/hud/hud@death_kar98.tga"));
	CHECK(wide);
	// these show how, whatever was held
	CHECK(!strcmp(BG_KillIcon(&def, "MOD_HEAD_SHOT", &wide), "killIconHeadShot"));
	CHECK(!wide);
	CHECK(!strcmp(BG_KillIcon(&def, "MOD_MELEE", &wide), "killIconMelee"));
	CHECK(!strcmp(BG_KillIcon(&def, "MOD_FALLING", &wide), "killIconFalling"));
	CHECK(!strcmp(BG_KillIcon(&def, "MOD_SUICIDE", &wide), "killIconSuicide"));
	CHECK(!strcmp(BG_KillIcon(&def, "MOD_CRUSH", &wide), "killIconCrush"));
	CHECK(!strcmp(BG_KillIcon(&def, "MOD_WATER", &wide), "killIconDrown"));
	CHECK(!strcmp(BG_KillIcon(NULL, "MOD_TRIGGER_HURT", &wide), "killIconDied"));
	// no weapon, or one without an icon
	CHECK(!strcmp(BG_KillIcon(NULL, "MOD_RIFLE_BULLET", &wide), "killIconDied"));
	def.killIcon[0] = 0;
	CHECK(!strcmp(BG_KillIcon(&def, "MOD_RIFLE_BULLET", &wide), "killIconDied"));
	CHECK(!wide);
}

// a round-by-round reload has its own sounds for opening and closing
static void SoundsEachStepOfAReload(void) {
	weaponDef_t def;

	memset(&def, 0, sizeof(def));
	strcpy(def.reloadSound, "loop");
	strcpy(def.reloadEmptySound, "empty");
	strcpy(def.reloadStartSound, "open");
	strcpy(def.reloadEndSound, "close");
	CHECK(!strcmp(BG_ReloadEventSound(&def, RELOAD_EV_START, 0), "open"));
	CHECK(!strcmp(BG_ReloadEventSound(&def, RELOAD_EV_LOOP | RELOAD_EV_ADD, 2), "loop"));
	CHECK(!strcmp(BG_ReloadEventSound(&def, RELOAD_EV_LOOP, 0), "empty"));
	CHECK(!strcmp(BG_ReloadEventSound(&def, RELOAD_EV_END, 5), "close"));
	CHECK(!strcmp(BG_ReloadEventSound(&def, RELOAD_EV_DONE, 5), ""));
	// others hear the opening too
	def.segmentedReload = 1;
	def.reloadStartTime = 1.8f;
	CHECK(!strcmp(BG_WeaponActionSound(&def, WEAPON_ACT_RELOAD_START), "open"));
}

// as the stock game: the mouse slows by the share of the view left on the sights
static void SlowsTheMouseWithTheZoom(void) {
	CHECK(BG_AdsSensitivity(10, 80) == 0.125f);
	CHECK(BG_AdsSensitivity(0, 80) == 1.0f);	// not aiming
}

// the fire mode switch: a second weapon file in the same slot
static void SwitchesFireMode(void) {
	weaponDef_t def;

	memset(&def, 0, sizeof(def));
	def.altDropTime = 0.66f;
	CHECK(BG_WeaponAltMsec(&def, &def) == 660);
	// not in the middle of a shot, a raise or a swing; a reload it cancels
	CHECK(!BG_WeaponCanSwitchMode(&def, 0, 0));
	strcpy(def.altWeapon, "bar_slow_mp");
	CHECK(BG_WeaponCanSwitchMode(&def, 0, 0));
	CHECK(!BG_WeaponCanSwitchMode(&def, 50, 0));
	CHECK(!BG_WeaponCanSwitchMode(&def, 0, 200));
}

// stock maps place "mpweapon_bazooka", whose weapon file is bazooka_mp
static void FindsThePlacedWeapon(void) {
	char name[64];

	Stub_SetFile("weapons/mp/test_mp", "WEAPONFILE\\damage\\45");
	BG_PlacedWeaponName("mpweapon_test", name, sizeof(name));
	CHECK(!strcmp(name, "test_mp"));
	// a dropped weapon already has the whole name
	BG_PlacedWeaponName("weapon_test_mp", name, sizeof(name));
	CHECK(!strcmp(name, "test_mp"));
	// there is a single player file of the short name too: a map means the _mp
	Stub_SetOtherFile("weapons/sp/test", "WEAPONFILE\\damage\\1");
	BG_PlacedWeaponName("mpweapon_test", name, sizeof(name));
	CHECK(!strcmp(name, "test_mp"));
	Stub_SetOtherFile("weapons/sp/test", NULL);
	// a whole name is not given a second "_mp" to look for
	Stub_SetOtherFile("weapons/mp/test_mp_mp", "WEAPONFILE\\damage\\1");
	BG_PlacedWeaponName("weapon_test_mp", name, sizeof(name));
	CHECK(!strcmp(name, "test_mp"));
	Stub_SetOtherFile("weapons/mp/test_mp_mp", NULL);
	// with neither file, the class says what was asked for
	BG_PlacedWeaponName("mpweapon_nothing", name, sizeof(name));
	CHECK(!strcmp(name, "nothing"));
}

// no weapon file names these; the stock game picks the swing by the weapon
static void SoundsAMeleeSwing(void) {
	weaponDef_t def;

	memset(&def, 0, sizeof(def));
	strcpy(def.weaponType, "bullet");
	CHECK(!strcmp(BG_WeaponActionSound(&def, WEAPON_ACT_MELEE), "melee_swing_small"));
	def.rifleBullet = 1;
	CHECK(!strcmp(BG_WeaponActionSound(&def, WEAPON_ACT_MELEE), "melee_swing_large"));
	def.rifleBullet = 0;
	strcpy(def.weaponType, "projectile");
	CHECK(!strcmp(BG_WeaponActionSound(&def, WEAPON_ACT_MELEE), "melee_swing_large"));
	strcpy(def.weaponType, "grenade");
	CHECK(!strcmp(BG_WeaponActionSound(&def, WEAPON_ACT_MELEE), "melee_swing_small"));
}

static void ReadsPickupSounds(void) {
	weaponDef_t def;

	Stub_SetFile("weapons/mp/test_mp",
		"WEAPONFILE\\pickupSound\\weap_pickup\\ammoPickupSound\\weap_ammo_pickup");
	CHECK(BG_ParseWeaponDef("test_mp", &def));
	CHECK(!strcmp(def.pickupSound, "weap_pickup"));
	CHECK(!strcmp(def.ammoPickupSound, "weap_ammo_pickup"));
	Stub_SetFile("weapons/mp/test_mp", "WEAPONFILE\\pullbackSound\\weap_pin");
	CHECK(BG_ParseWeaponDef("test_mp", &def));
	CHECK(!strcmp(def.pullbackSound, "weap_pin"));
	// the stock game fills these in when a file leaves them out
	Stub_SetFile("weapons/mp/test_mp", "WEAPONFILE\\damage\\1\\raiseSound\\");
	CHECK(BG_ParseWeaponDef("test_mp", &def));
	CHECK(!strcmp(def.pickupSound, "weap_pickup"));
	CHECK(!strcmp(def.ammoPickupSound, "weap_ammo_pickup"));
	CHECK(!strcmp(def.raiseSound, "weap_raise"));
	CHECK(!strcmp(def.putawaySound, "weap_putaway"));
}

// pulled on a weapon with nothing left, the trigger clicks twice a second
static void ClicksWhenDry(void) {
	int timer = 0;

	CHECK(BG_DryFireStep(&timer, 50, qtrue, 0, 0));
	CHECK(!BG_DryFireStep(&timer, 499, qtrue, 0, 0));
	CHECK(BG_DryFireStep(&timer, 1, qtrue, 0, 0));
	// letting go and pulling again clicks at once
	CHECK(!BG_DryFireStep(&timer, 50, qfalse, 0, 0));
	CHECK(BG_DryFireStep(&timer, 50, qtrue, 0, 0));
	timer = 0;
	CHECK(!BG_DryFireStep(&timer, 50, qtrue, 1, 0));
	// with rounds in reserve it reloads instead
	CHECK(!BG_DryFireStep(&timer, 50, qtrue, 0, 5));
}

// the aimed clip of an action, where the file has one
static void PicksTheAimedClip(void) {
	CHECK(BG_PickClip(qfalse, 1, 2) == 1);
	CHECK(BG_PickClip(qtrue, 1, 2) == 2);
	CHECK(BG_PickClip(qtrue, 1, 0) == 1);
}

int main(void) {
	ReadsAMapMachineGun();
	PicksTheAimedClip();
	ClicksWhenDry();
	ReadsPickupSounds();
	SoundsAMeleeSwing();
	FindsThePlacedWeapon();
	SwitchesFireMode();
	BouncesAGrenadeAsTheStockGame();
	SlowsTheMouseWithTheZoom();
	SoundsEachStepOfAReload();
	ShrinksTheReticle();
	FitsTheClipToTheWeaponsTime();
	ReadsTheMachineGunSounds();
	LoopsTheFireSoundUntilTheFiringStops();
	ReadsSoundAliases();
	NamesItsExplosionEffect();
	NamesItsProjectile();
	ThrowsAndExplodesAsTheWeaponFileSays();
	WeaponWeightSlowsThePlayer();
	DamageFallsOffWithRange();
	PicksWhatOtherPlayersSee();
	MeleesOncePerPressAfterTheDelay();
	CannotMeleeWithoutMeleeDamage();
	ZoomsWithTheSights();
	RaisesAndLowersTheSightsInTheirOwnTimes();
	ReadsSemiAuto();
	FiresAnAutomaticAtItsFireTime();
	FiresASemiAutomaticOncePerPull();
	WaitsWhenTheWeaponCannotFire();
	KeepsTheShotPoseWithNothingLeftAndNoEmptyPose();
	HoldsASemiAutomaticBroughtUpWithTheTriggerHeld();
	CyclesABoltActionAfterItsFireTime();
	SwitchesInTheOldDropAndTheNewRaiseTime();
	ThrowsAwayASpentClipOnlyWeapon();
	ThrowsAGrenadeWhenTheTriggerIsLetGo();
	PullsThePinBeforeThrowing();
	CooksAGrenadeInTheHand();
	BlowsUpAGrenadeCookedTooLong();
	NumbersGrenadesAndRocketsForTheClient();
	FadesMoveOffsetsWhileAiming();
	ReadsFields();
	RejectsAMissingFile();
	RejectsAFileWithoutTheHeader();
	TestActionSound();
	InterruptsAReload();
	IconsKills();
	return TEST_RESULT();
}
