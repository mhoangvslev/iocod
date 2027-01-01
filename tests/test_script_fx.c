// loadFx names an effect for the clients and playFx raises an event for it
#include "g_local.h"
#include "g_fx.h"
#include "test.h"

static char configstring[MAX_CONFIGSTRINGS][MAX_QPATH];
static gentity_t event;
static int events;

void trap_SetConfigstring(int num, const char *string) {
	Q_strncpyz(configstring[num], string, MAX_QPATH);
}

gentity_t *G_TempEntity(vec3_t origin, int type) {
	memset(&event, 0, sizeof(event));
	VectorCopy(origin, event.s.pos.trBase);		// where G_TempEntity puts it
	event.s.eType = ET_EVENTS + type;
	events++;
	return &event;
}

int main(void) {
	const vec3_t origin = { 1, 2, 3 }, forward = { 5, 0, 0 };
	char name[MAX_QPATH];
	int i;

	// the players' configstrings come first
	CHECK(CS_EFFECTS >= CS_CHARACTERS + MAX_CLIENTS);
	CHECK(CS_MAX <= MAX_CONFIGSTRINGS);

	CHECK(G_FxRegister("fx/a.efx") == 1);
	CHECK(G_FxRegister("fx/b.efx") == 2);
	CHECK(G_FxRegister("FX/A.efx") == 1);
	CHECK(G_FxRegister("") == 0);
	CHECK(!strcmp(configstring[CS_EFFECTS + 1], "fx/b.efx"));

	G_FxPlay(2, origin, forward);
	CHECK(events == 1);
	CHECK(event.s.eType == ET_EVENTS + EV_PLAY_FX);
	CHECK(event.s.eventParm == 2);
	CHECK(event.s.pos.trBase[2] == 3);
	CHECK(event.s.origin2[0] == 1 && event.s.origin2[2] == 0);	// unit length

	G_FxPlay(1, origin, NULL);
	CHECK(event.s.origin2[2] == 1);								// up

	G_FxPlay(0, origin, NULL);
	G_FxPlay(3, origin, NULL);									// never registered
	CHECK(events == 2);

	// a missile shows the effect it was launched with, where it blows up
	{
		gentity_t missile;

		memset(&missile, 0, sizeof(missile));
		missile.explosionFx = 2;
		VectorSet(missile.r.currentOrigin, 4, 5, 6);
		G_FxExplode(&missile, forward, 0);
		CHECK(events == 3);
		CHECK(event.s.eventParm == 2);
		CHECK(event.s.pos.trBase[0] == 4);
		CHECK(event.s.origin2[0] == 1);
		missile.explosionFx = 0;
		G_FxExplode(&missile, forward, 0);
		CHECK(events == 3);

		Stub_SetFile("fx/iw_impacts.csv", "grenade_explode,default,fx\\x\\generic.efx\n"
			"grenade_explode,wood,fx\\x\\wood.efx\n");
		// without an effect of its own: the impact table's, for its type and the surface
		strcpy(missile.explosionType, "grenade");
		G_FxExplode(&missile, forward, 21 << 20);
		CHECK(events == 4);
		CHECK(!strcmp(configstring[CS_EFFECTS + event.s.eventParm - 1], "fx/x/wood.efx"));
		G_FxExplode(&missile, forward, 0);
		CHECK(!strcmp(configstring[CS_EFFECTS + event.s.eventParm - 1], "fx/x/generic.efx"));
		G_FxReset();

		// bullets: by the weapon's class, on what they hit; sky takes none
		Stub_SetFile("fx/gmi_impacts.csv", "bullet_rifle_normal,wood,fx\\x\\rifle_wood.efx\n"
			"bullet_hmg_normal,default,fx\\x\\hmg.efx\n");
		events = 0;
		G_FxBulletImpact("rifle", origin, forward, 21 << 20);
		CHECK(events == 1);
		CHECK(!strcmp(configstring[CS_EFFECTS + event.s.eventParm - 1], "fx/x/rifle_wood.efx"));
		CHECK(event.s.pos.trBase[2] == 3);
		G_FxBulletImpact("turret", origin, forward, 0);
		CHECK(!strcmp(configstring[CS_EFFECTS + event.s.eventParm - 1], "fx/x/hmg.efx"));
		G_FxBulletImpact("rifle", origin, forward, SURF_SKY);
		G_FxBulletImpact("", origin, forward, 21 << 20);
		CHECK(events == 2);
		G_FxReset();
		events = 5;
		G_FxRegister("fx/a.efx");
		G_FxRegister("fx/b.efx");
	}

	for (i = 3; i <= MAX_SCRIPT_EFFECTS; i++) {
		Com_sprintf(name, sizeof(name), "fx/%i.efx", i);
		CHECK(G_FxRegister(name) == i);
	}
	CHECK(G_FxRegister("fx/one_too_many.efx") == 0);

	G_FxReset();
	CHECK(G_FxRegister("fx/b.efx") == 1);
	return TEST_RESULT();
}
