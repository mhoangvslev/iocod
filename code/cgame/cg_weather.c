/*
===========================================================================
This file is part of iocod, an engine for Call of Duty 1 / United Offensive.
===========================================================================
*/

// Snow that comes and goes in a running map. The server says when in CS_WEATHER (bg_weather.h).
// Here: the fog, what the renderer is told (r_sceneSnow) and the falling flakes.

#include "cg_local.h"
#include "../qcommon/bg_weather.h"

#define MAX_FLAKES 2000
#define FLAKE_SIZE 0.9f

static weather_t weather;
static qhandle_t flakeShader[3];

void CG_ParseWeather( void ) {
	BG_ParseWeather( CG_ConfigString( CS_WEATHER ), &weather );
}

static void CG_AddFlake( int i, const vec3_t origin ) {
	polyVert_t	verts[4];
	int			k;

	for ( k = 0; k < 4; k++ ) {
		const float side = k == 1 || k == 2 ? FLAKE_SIZE : -FLAKE_SIZE;
		const float rise = k < 2 ? -FLAKE_SIZE : FLAKE_SIZE;

		VectorMA( origin, side, cg.refdef.viewaxis[1], verts[k].xyz );
		VectorMA( verts[k].xyz, rise, cg.refdef.viewaxis[2], verts[k].xyz );
		verts[k].st[0] = side > 0;
		verts[k].st[1] = rise < 0;
		verts[k].modulate[0] = verts[k].modulate[1] = verts[k].modulate[2] = 200;
		verts[k].modulate[3] = 255;
	}
	trap_R_AddPolyToScene( flakeShader[i % 3], 4, verts );
}

// Flakes are drawn where they can see the sky
static void CG_AddSnowfall( float amount ) {
	const int	count = (int)( amount * MAX_FLAKES );
	int			i;

	if ( !flakeShader[0] ) {
		for ( i = 0; i < 3; i++ ) {
			flakeShader[i] = trap_R_RegisterShader( va( "snow/snow_flake_%c", 'a' + i ) );
		}
	}
	for ( i = 0; i < count; i++ ) {
		vec3_t	origin, above;
		trace_t	trace;

		BG_SnowFlake( i, cg.time, cg.refdef.vieworg, origin );
		VectorSet( above, origin[0], origin[1], origin[2] + 8192 );
		trap_CM_BoxTrace( &trace, origin, above, NULL, NULL, 0, CONTENTS_SOLID );
		if ( trace.startsolid || ( trace.fraction < 1.0f && !( trace.surfaceFlags & SURF_SKY ) ) ) {
			continue;
		}
		CG_AddFlake( i, origin );
	}
}

void CG_Weather( void ) {
	static char	lastFog[MAX_STRING_CHARS];
	static int	lastSnow = -1;
	char		fog[MAX_STRING_CHARS];
	float		amount = BG_WeatherAmount( &weather, cg.time );
	int			step = (int)( amount * 255 );

	BG_WeatherFog( CG_ConfigString( CS_SCENEFOG ), amount, fog, sizeof( fog ) );
	if ( strcmp( fog, lastFog ) || !cg.clientFrame ) {
		Q_strncpyz( lastFog, fog, sizeof( lastFog ) );
		trap_Cvar_Set( "r_sceneFog", fog );
	}
	if ( step != lastSnow || !cg.clientFrame ) {
		lastSnow = step;
		trap_Cvar_Set( "r_sceneSnow", va( "%g", step / 255.0f ) );
	}
	if ( amount > 0 ) {
		CG_AddSnowfall( amount );
	}
}
