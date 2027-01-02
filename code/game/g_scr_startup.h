/*
Which scripts a level starts with. Not every level has a gametype: a
multiplayer map (maps/mp/) does, a single player level does not.
*/
#pragma once

#include "../qcommon/q_shared.h"

typedef enum {
	G_SCR_MODE_GAMETYPE,	// a gametype runs the match and spawns the players
	G_SCR_MODE_LEVEL		// the map script alone runs the level
} g_scrMode_t;

typedef struct {
	g_scrMode_t	mode;
	char		mapName[MAX_QPATH];			// without maps/, mp/ and .bsp
	// script names have no .gsc; one that does not apply is empty
	char		gametype[16];
	char		gametypeScript[MAX_QPATH];
	char		callbackScript[MAX_QPATH];	// CodeCallback_*
	char		mapScript[MAX_QPATH];
	char		mapScriptFallback[MAX_QPATH];	// tried if mapScript is missing
} g_scrStartup_t;

typedef qboolean (*g_scrScriptExists_t)( const char *script );

void G_ScrNormalizeMapName( const char *rawMapName, char *out, int outSize );

// What a script reads for a cvar holding value: g_gametype holds Q3's numbers
// when nobody set a name, and scripts compare it with the script's name
const char *G_ScrCvarValue( const char *name, const char *value, const char *gametype );

// rawMapName is the server's mapname, gametypeCvar the value of g_gametype
void G_ScrPlanStartup( const char *rawMapName, const char *gametypeCvar,
		g_scrScriptExists_t exists, g_scrStartup_t *out );
