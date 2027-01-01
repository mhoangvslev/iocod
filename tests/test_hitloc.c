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

// what the bone trace found wins over the guess from the height of the hit
static void PrefersTheTracedLocation(void) {
	static gentity_t	target, other;
	vec3_t				point = { 0, 0, 70 }, elsewhere = { 0, 0, 1 };

	CHECK(G_TracedHitLoc(&target, point) == HITLOC_NONE);
	G_SetTracedHitLoc(&target, point, HITLOC_LEFT_HAND);
	CHECK(G_TracedHitLoc(&target, point) == HITLOC_LEFT_HAND);
	CHECK(G_CalcHitLocFromPoint(point, &target) == HITLOC_LEFT_HAND);
	// another player, or a blast somewhere else, knows nothing of it
	CHECK(G_TracedHitLoc(&other, point) == HITLOC_NONE);
	CHECK(G_CalcHitLocFromPoint(elsewhere, &target) == HITLOC_RIGHT_FOOT);
	G_SetTracedHitLoc(NULL, point, HITLOC_NONE);
	CHECK(G_CalcHitLocFromPoint(point, &target) == HITLOC_HEAD);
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

// the killed callback is told where the killing damage hit
static void KillReportsWhereItWasHit(void) {
	CHECK(G_KillHitLoc(HITLOC_HEAD, MOD_HEAD_SHOT) == HITLOC_HEAD);
	CHECK(G_KillHitLoc(HITLOC_LEFT_FOOT, MOD_FALLING) == HITLOC_LEFT_FOOT);
	// nobody shot a suicide or a telefrag, whatever hit them before
	CHECK(G_KillHitLoc(HITLOC_HEAD, MOD_SUICIDE) == HITLOC_NONE);
	CHECK(G_KillHitLoc(HITLOC_HEAD, MOD_TELEFRAG) == HITLOC_NONE);
}

int main(void) {
	KillReportsWhereItWasHit();
	DefaultsWithoutAFile();
	ReadsMultipliersFromTheTable();
	KeepsDefaultsOnABadHeader();
	PrefersTheTracedLocation();
	NamesAndIndexesAgree();
	return TEST_RESULT();
}
