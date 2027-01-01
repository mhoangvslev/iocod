// CoD1 weapon definition files
#include "q_shared.h"
#include "bg_weapon_cod1.h"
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
		"\\reloadEmptySound\\weap_test_empty\\raiseSound\\weap_raise"
		"\\putawaySound\\weap_away\\pickupSound\\weap_pickup");
	CHECK(BG_ParseWeaponDef("test_mp", &weapon));
	CHECK(!strcmp(weapon.fireSound, "weap_test_fire"));
	CHECK(!strcmp(weapon.lastShotSound, "weap_test_last"));
	CHECK(!strcmp(weapon.reloadSound, "weap_test_reload"));
	CHECK(!strcmp(weapon.reloadEmptySound, "weap_test_empty"));
	CHECK(!strcmp(weapon.raiseSound, "weap_raise"));
	CHECK(!strcmp(weapon.putawaySound, "weap_away"));
}

int main(void) {
	ReadsSoundAliases();
	FadesMoveOffsetsWhileAiming();
	ReadsFields();
	RejectsAMissingFile();
	RejectsAFileWithoutTheHeader();
	return TEST_RESULT();
}
