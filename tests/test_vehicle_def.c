// UO vehicle definition files; the contents here are made up
#include "g_vehicle_def.h"
#include "test.h"

static vehicleDef_t def;

static void ReadsFields(void) {
	Stub_SetFile("vehicles/test_mp",
		"VEHICLEFILE\\type\\tank\\maxSpeed\\10\\rotRate\\45\\texureScroll\\1"
		"\\turretWeapon\\test_gun_mp\\dmgScaleFront\\50\\unknownKey\\7\\impactSnd\\"
		"\\engineSndSpeed\\5\\turretRotRate\\30\n");
	CHECK(G_LoadVehicleDef("test_mp", &def));
	CHECK(!strcmp(def.type, "tank"));
	CHECK(def.maxSpeed == 176.0f);		// miles per hour to inches per second
	CHECK(def.engineSndSpeed == 88.0f);
	CHECK(def.rotRate == 45);
	CHECK(def.texureScroll == 1);
	CHECK(!strcmp(def.turretWeapon, "test_gun_mp"));
	CHECK(def.dmgScaleFront == 50);
	CHECK(def.impactSnd[0] == '\0');
	CHECK(def.turretRotRate == 30);
	CHECK(def.accel == 0);				// not in the file
}

int main(void) {
	ReadsFields();
	Stub_SetFile("vehicles/test_mp", NULL);
	CHECK(!G_LoadVehicleDef("test_mp", &def));
	Stub_SetFile("vehicles/test_mp", "maxSpeed\\10");
	CHECK(!G_LoadVehicleDef("test_mp", &def));
	return TEST_RESULT();
}
