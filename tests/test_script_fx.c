// loadFx names an effect for the clients and playFx raises an event for it
#include "g_local.h"
#include "g_fx.h"
#include "test.h"

static char configstring[MAX_CONFIGSTRINGS][MAX_QPATH];
static gentity_t event;
static int events;
static char models[8][MAX_QPATH];
static int modelCount;
static char serverCommand[MAX_STRING_CHARS];
static int serverCommands;
static int smokeFill;
level_locals_t level;

int trap_Cvar_VariableIntegerValue(const char *name) {
	return !strcmp(name, "g_smokeFill") ? smokeFill : 0;
}

int G_ModelIndex(char *name) {
	Q_strncpyz(models[++modelCount], name, MAX_QPATH);
	return modelCount;
}

void trap_SendServerCommand(int clientNum, const char *text) {
	CHECK(clientNum == -1);
	Q_strncpyz(serverCommand, text, sizeof(serverCommand));
	serverCommands++;
}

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

// a floor of wood at height 3; a trace that starts in it hits no surface
void trap_Trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentmask ) {
	memset( results, 0, sizeof( *results ) );
	results->fraction = 1;
	if ( start[2] <= 3 ) {
		results->startsolid = results->allsolid = qtrue;
		results->fraction = 0;
	} else if ( end[2] <= 3 ) {
		results->fraction = ( start[2] - 3 ) / ( start[2] - end[2] );
		results->surfaceFlags = 21 << 20;
	}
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

		// one that goes off at rest takes the surface under it, also when
		// snapping its origin has put it level with the floor
		missile.r.currentOrigin[2] = 3;
		G_FxExplodeAtRest(&missile, forward);
		CHECK(!strcmp(configstring[CS_EFFECTS + event.s.eventParm - 1], "fx/x/wood.efx"));
		missile.r.currentOrigin[2] = 500;							// in the air
		G_FxExplodeAtRest(&missile, forward);
		CHECK(!strcmp(configstring[CS_EFFECTS + event.s.eventParm - 1], "fx/x/generic.efx"));
		G_FxReset();

		// UO names the smoke grenade's rows "smoke_grenade_explode", in its own table
		Stub_SetFile("fx/iw_impacts.csv", "grenade_explode,default,fx\\x\\generic.efx\n");
		Stub_SetFile("fx/gmi_impacts.csv", "smoke_grenade_explode,default,fx\\x\\smoke.efx\n"
			"molotov_explode_normal,default,fx\\x\\molotov.efx\n");
		strcpy(missile.explosionType, "smoke");
		events = 0;
		G_FxExplode(&missile, forward, 0);
		CHECK(events == 1);
		CHECK(!strcmp(configstring[CS_EFFECTS + event.s.eventParm - 1], "fx/x/smoke.efx"));
		strcpy(missile.explosionType, "molotov");
		G_FxExplode(&missile, forward, 0);
		CHECK(!strcmp(configstring[CS_EFFECTS + event.s.eventParm - 1], "fx/x/molotov.efx"));
		CHECK(serverCommands == 0);
		G_FxReset();

		// a launched grenade is drawn with its weapon's projectile model, until it blows up
		{
			weaponDef_t weapon;

			memset(&weapon, 0, sizeof(weapon));
			memset(&missile, 0, sizeof(missile));
			strcpy(weapon.projectileModel, "xmodel/test_nade");
			strcpy(weapon.projExplosionType, "grenade");
			G_FxMissile(&missile, &weapon);
			CHECK(modelCount == 1 && missile.s.modelindex == 1);
			CHECK(!strcmp(models[1], "xmodel/test_nade"));
			CHECK(!strcmp(missile.explosionType, "grenade"));
			G_FxExplode(&missile, forward, 0);
			CHECK(missile.s.modelindex == 0);
			CHECK(serverCommands == 0 && missile.s.generic1 == 0);	// the usual bang

			// a blast sound of its own replaces the usual one
			strcpy(weapon.projExplosionSound, "test_explode");
			missile.s.number = 70;
			VectorSet(missile.r.currentOrigin, 4, 5, 6);
			G_FxMissile(&missile, &weapon);
			G_FxExplode(&missile, forward, 0);
			CHECK(serverCommands == 1);
			CHECK(!strcmp(serverCommand, "snd \"test_explode\" 70 4 5 6"));
			CHECK(missile.s.generic1 == 1);

			// no model, none drawn
			weapon.projectileModel[0] = 0;
			G_FxMissile(&missile, &weapon);
			CHECK(missile.s.modelindex == 0);
		}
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

	// bullets through smoke that fills the space are passed on to the clients
	{
		const vec3_t from = { 0, -600, 12 }, to = { 0, 600, 12 }, wide = { 900, 600, 12 };
		const vec3_t ground = { 0, 0, 0 };
		int smoke = G_FxRegister("fx/explosions/grenadesmoke_generic.efx");

		level.time = 1000;
		G_FxPlay(smoke, ground, NULL);					// g_smokeFill off
		events = 0;
		G_SmokeShot(from, to);
		CHECK(events == 0);

		smokeFill = 1;
		G_FxPlay(smoke, ground, NULL);
		events = 0;
		G_SmokeShot(wide, wide);
		CHECK(events == 0);
		G_SmokeShot(from, to);
		CHECK(events == 1);
		CHECK(event.s.eType == ET_EVENTS + EV_SMOKE_SHOT);
		CHECK(event.s.pos.trBase[1] == -600 && event.s.origin2[1] == 600);
		CHECK(event.r.svFlags & SVF_BROADCAST);

		level.time += 60000;							// it is long gone
		G_SmokeShot(from, to);
		CHECK(events == 1);
		G_FxReset();
	}
	return TEST_RESULT();
}
