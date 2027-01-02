/*
===========================================================================
This file is part of iocod, an engine for Call of Duty 1 / United Offensive.
===========================================================================
*/

// Snow that a map script (setWeather) or the server (g_weather, g_weatherTime) turns on and off in
// a running map. Clients are told by CS_WEATHER.

#include "g_local.h"
#include "../qcommon/bg_weather.h"

// the stock alias for wind over snow, looped as ambientPlay does
#define SNOW_AMBIENT "ambient_mp_hurtgen"

static weather_t	weather;
static char			cvarSeen[32];
static char			mapAmbient[MAX_STRING_CHARS];
static int			levelStart;

void G_InitWeather( void ) {
	Com_Memset( &weather, 0, sizeof( weather ) );
	cvarSeen[0] = '\0';
	levelStart = level.time;
	trap_Cvar_Register( NULL, "g_weather", "", 0 );
	trap_Cvar_Register( NULL, "g_weatherTime", "30", CVAR_ARCHIVE );
}

void G_SetWeather( const char *name, float seconds ) {
	const float	amount = BG_WeatherByName( name );
	char		text[64];

	if ( amount < 0 ) {
		G_Printf( "unknown weather '%s': snow or clear\n", name );
		return;
	}
	if ( amount == weather.to ) {
		return;
	}
	if ( amount > 0 ) {
		trap_GetConfigstring( CS_MUSIC, mapAmbient, sizeof( mapAmbient ) );
		trap_SetConfigstring( CS_MUSIC, SNOW_AMBIENT );
	} else {
		trap_SetConfigstring( CS_MUSIC, mapAmbient );
	}
	BG_ChangeWeather( &weather, amount, level.time, (int)( seconds * 1000 ) );
	BG_WeatherString( &weather, text, sizeof( text ) );
	trap_SetConfigstring( CS_WEATHER, text );
}

void G_WeatherFrame( void ) {
	char name[sizeof( cvarSeen )];

	trap_Cvar_VariableStringBuffer( "g_weather", name, sizeof( name ) );
	if ( !name[0] || !strcmp( name, cvarSeen ) ) {
		return;
	}
	Q_strncpyz( cvarSeen, name, sizeof( cvarSeen ) );
	// set before the map: it starts that way
	G_SetWeather( name, level.time - levelStart < 2000 ? 0 : trap_Cvar_VariableValue( "g_weatherTime" ) );
}
