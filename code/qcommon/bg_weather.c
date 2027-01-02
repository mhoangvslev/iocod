/*
===========================================================================
This file is part of iocod, an engine for Call of Duty 1 / United Offensive.
===========================================================================
*/

#include "q_shared.h"
#include "bg_weather.h"

void BG_ParseWeather( const char *text, weather_t *weather ) {
	if ( sscanf( text, "%f %f %d %d", &weather->from, &weather->to,
			&weather->start, &weather->duration ) != 4 ) {
		Com_Memset( weather, 0, sizeof( *weather ) );
	}
}

void BG_WeatherString( const weather_t *weather, char *out, int outSize ) {
	Com_sprintf( out, outSize, "%g %g %d %d", weather->from, weather->to,
		weather->start, weather->duration );
}

float BG_WeatherAmount( const weather_t *weather, int time ) {
	float part;

	if ( weather->duration <= 0 ) {
		return time >= weather->start ? weather->to : weather->from;
	}
	part = Com_Clamp( 0, 1, (float)( time - weather->start ) / weather->duration );
	return weather->from + ( weather->to - weather->from ) * part;
}

void BG_ChangeWeather( weather_t *weather, float to, int time, int duration ) {
	weather->from = BG_WeatherAmount( weather, time );
	weather->to = Com_Clamp( 0, 1, to );
	weather->start = time;
	weather->duration = duration > 0 ? duration : 0;
}

float BG_WeatherByName( const char *name ) {
	if ( !Q_stricmp( name, "snow" ) ) {
		return 1.0f;
	}
	return Q_stricmp( name, "clear" ) ? -1.0f : 0.0f;
}

// The snow's fog: linear, as mp_foy's is, but closer and paler
#define SNOW_FOG_NEAR 300.0f
#define SNOW_FOG_FAR 5000.0f

void BG_WeatherFog( const char *mapFog, float amount, char *out, int outSize ) {
	static const float snow[3] = { 0.6f, 0.64f, 0.7f };
	float mode, near, far, colour[3];
	int i;

	if ( amount <= 0 ) {
		Q_strncpyz( out, mapFog, outSize );
		return;
	}
	if ( sscanf( mapFog, "%f %f %f %f %f %f", &mode, &near, &far,
			&colour[0], &colour[1], &colour[2] ) != 6 || mode != 1 ) {
		// none, or exponential: come in from far off
		near = 8000;
		far = 60000;
		VectorCopy( snow, colour );
	}
	near += ( SNOW_FOG_NEAR - near ) * amount;
	far += ( SNOW_FOG_FAR - far ) * amount;
	for ( i = 0; i < 3; i++ ) {
		colour[i] += ( snow[i] - colour[i] ) * amount;
	}
	Com_sprintf( out, outSize, "1 %g %g %g %g %g", near, far, colour[0], colour[1], colour[2] );
}

// The same number for the same flake every time, 0 to 1
static float FlakeRandom( int i, int salt ) {
	unsigned int h = (unsigned int)i * 2654435761u + (unsigned int)salt * 40503u;

	h ^= h >> 15;
	h *= 2246822519u;
	h ^= h >> 13;
	return ( h & 0xFFFF ) / 65536.0f;
}

// v, moved by whole sizes into [low, low + size)
static float Wrap( float v, float low, float size ) {
	float part = fmodf( v - low, size );

	return low + ( part < 0 ? part + size : part );
}

void BG_SnowFlake( int i, int time, const vec3_t eye, vec3_t out ) {
	const float seconds = ( time % 3600000 ) * 0.001f;
	const float speed = 90.0f + 60.0f * FlakeRandom( i, 1 );
	const float sway = seconds * 1.3f + 6.28f * FlakeRandom( i, 2 );

	out[0] = Wrap( FlakeRandom( i, 3 ) * SNOW_BOX + 12.0f * sinf( sway ), eye[0] - SNOW_BOX / 2, SNOW_BOX );
	out[1] = Wrap( FlakeRandom( i, 4 ) * SNOW_BOX + 12.0f * cosf( sway ), eye[1] - SNOW_BOX / 2, SNOW_BOX );
	out[2] = Wrap( FlakeRandom( i, 5 ) * SNOW_TALL - speed * seconds, eye[2] + SNOW_ABOVE - SNOW_TALL, SNOW_TALL );
}
