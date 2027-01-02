#ifndef BG_WEATHER_H
#define BG_WEATHER_H

// Snow over the map, 0 clear to 1 all of it, moving from one amount to another over a time. The
// server puts it in CS_WEATHER: "<from> <to> <start> <duration>", times in server milliseconds.
typedef struct {
	float from, to;
	int start, duration;
} weather_t;

void BG_ParseWeather( const char *text, weather_t *weather );
void BG_WeatherString( const weather_t *weather, char *out, int outSize );
void BG_ChangeWeather( weather_t *weather, float to, int time, int duration );
float BG_WeatherAmount( const weather_t *weather, int time );
// "snow" and "clear"; -1 for a name that is neither
float BG_WeatherByName( const char *name );
// The fog to draw (as CS_SCENEFOG has it, see g_fog.c) with the map's and the snow's amount
void BG_WeatherFog( const char *mapFog, float amount, char *out, int outSize );

#define SNOW_BOX 1200.0f		// across, centred on the eye
#define SNOW_TALL 700.0f
#define SNOW_ABOVE 400.0f		// of the eye, where flakes start
// Where flake number i is. Flakes are fixed in the world and wrap around the box as the eye moves.
void BG_SnowFlake( int i, int time, const vec3_t eye, vec3_t out );

#endif
