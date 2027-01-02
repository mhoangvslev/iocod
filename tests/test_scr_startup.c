// Only a multiplayer map starts a gametype
#include "test.h"
#include "q_shared.h"
#include "g_scr_startup.h"

static const char *present;

static qboolean Exists( const char *script ) {
	return present && !strcmp( script, present );
}

// a multiplayer map gets the gametype, the callbacks and its own script
static void CheckGametype( const g_scrStartup_t *s, const char *map ) {
	CHECK( s->mode == G_SCR_MODE_GAMETYPE );
	CHECK( !strcmp( s->mapName, map ) );
	CHECK( !strcmp( s->callbackScript, "maps/mp/gametypes/_callbacksetup" ) );
	CHECK( !strcmp( s->mapScript, va( "maps/mp/%s", map ) ) );
	CHECK( !strcmp( s->mapScriptFallback, va( "maps/%s", map ) ) );
}

int main( void ) {
	g_scrStartup_t s;

	// stock multiplayer: the server's mapname keeps the mp/ directory
	present = "maps/mp/mp_carentan";
	G_ScrPlanStartup( "mp/mp_carentan", "tdm", Exists, &s );
	CheckGametype( &s, "mp_carentan" );
	CHECK( !strcmp( s.gametype, "tdm" ) );
	CHECK( !strcmp( s.gametypeScript, "maps/mp/gametypes/tdm" ) );

	// Quake 3's numbers, and an unknown gametype
	G_ScrPlanStartup( "mp/mp_carentan", "3", Exists, &s );
	CHECK( !strcmp( s.gametype, "tdm" ) );
	G_ScrPlanStartup( "mp/mp_carentan", "koth", Exists, &s );
	CHECK( !strcmp( s.gametype, "dm" ) );

	// United Offensive's Domination
	G_ScrPlanStartup( "mp/mp_carentan", "DOM", Exists, &s );
	CHECK( !strcmp( s.gametypeScript, "maps/mp/gametypes/dom" ) );
	// its CTF and Base Assault do not play yet, so they run dm
	G_ScrPlanStartup( "mp/mp_carentan", "ctf", Exists, &s );
	CHECK( !strcmp( s.gametype, "dm" ) );
	G_ScrPlanStartup( "mp/mp_carentan", "bas", Exists, &s );
	CHECK( !strcmp( s.gametype, "dm" ) );

	// a multiplayer map without a script of its own is still multiplayer
	present = "maps/mp_custom";
	G_ScrPlanStartup( "mp/mp_custom", "dm", Exists, &s );
	CheckGametype( &s, "mp_custom" );

	// outside maps/mp/ with a multiplayer script: multiplayer
	present = "maps/mp/test_room";
	G_ScrPlanStartup( "test_room", "dm", Exists, &s );
	CheckGametype( &s, "test_room" );

	// outside maps/mp/ with no script at all: as before
	present = NULL;
	G_ScrPlanStartup( "test_room", "dm", Exists, &s );
	CheckGametype( &s, "test_room" );

	// a single player level: its script, and no gametype or callbacks
	present = "maps/training";
	G_ScrPlanStartup( "training", "dm", Exists, &s );
	CHECK( s.mode == G_SCR_MODE_LEVEL );
	CHECK( !strcmp( s.mapName, "training" ) );
	CHECK( !strcmp( s.mapScript, "maps/training" ) );
	CHECK( !s.mapScriptFallback[0] );
	CHECK( !s.gametype[0] );
	CHECK( !s.gametypeScript[0] );
	CHECK( !s.callbackScript[0] );

	// the name forms a server may be given
	G_ScrPlanStartup( "maps\\training.bsp", "dm", Exists, &s );
	CHECK( s.mode == G_SCR_MODE_LEVEL );
	CHECK( !strcmp( s.mapName, "training" ) );

	// scripts read the gametype's name, whatever the cvar holds
	CHECK(!strcmp(G_ScrCvarValue("g_gametype", "0", "dm"), "dm"));
	CHECK(!strcmp(G_ScrCvarValue("G_GameType", "3", "tdm"), "tdm"));
	// other cvars, and a level without a gametype, read as they are
	CHECK(!strcmp(G_ScrCvarValue("g_speed", "190", "dm"), "190"));
	CHECK(!strcmp(G_ScrCvarValue("g_gametype", "0", ""), "0"));

	return TEST_RESULT();
}
