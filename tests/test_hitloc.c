// Hit location damage table
#include "g_local.h"
#include "g_hitloc.h"
#include "test.h"

#define TABLE "info/mp_lochit_dmgtable"

static void DefaultsWithoutAFile(void) {
	Stub_SetFile(TABLE, NULL);
	G_ParseHitLocDmgTable();
	CHECK(g_fHitLocDamageMult[HITLOC_HEAD] == 1.0f);
	CHECK(g_fHitLocDamageMult[HITLOC_GUN] == 0.0f);
}

static void ReadsMultipliersFromTheTable(void) {
	Stub_SetFile(TABLE, "LOCDMGTABLE\\head\\1.5\\torso_lower\\0.8\\left_foot\\0.4");
	G_ParseHitLocDmgTable();
	CHECK(g_fHitLocDamageMult[HITLOC_HEAD] == 1.5f);
	CHECK(g_fHitLocDamageMult[HITLOC_TORSO_LOWER] == 0.8f);
	CHECK(g_fHitLocDamageMult[HITLOC_LEFT_FOOT] == 0.4f);
	CHECK(g_fHitLocDamageMult[HITLOC_NECK] == 1.0f);
}

static void KeepsDefaultsOnABadHeader(void) {
	Stub_SetFile(TABLE, "NOTATABLE\\head\\1.5");
	G_ParseHitLocDmgTable();
	CHECK(g_fHitLocDamageMult[HITLOC_HEAD] == 1.0f);
}

static void NamesAndIndexesAgree(void) {
	int i;

	for (i = 0; i < HITLOC_NUM; i++) {
		CHECK(G_GetHitLocationIndexFromString(G_GetHitLocationString(i)) == i);
	}
	CHECK(G_GetHitLocationIndexFromString("HEAD") == HITLOC_HEAD);
	CHECK(G_GetHitLocationIndexFromString("tail") == HITLOC_NONE);
	CHECK(!strcmp(G_GetHitLocationString(HITLOC_NUM), "none"));
}

int main(void) {
	DefaultsWithoutAFile();
	ReadsMultipliersFromTheTable();
	KeepsDefaultsOnABadHeader();
	NamesAndIndexesAgree();
	return TEST_RESULT();
}
