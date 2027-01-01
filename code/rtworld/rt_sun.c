// Time of day for the ray tracing spike. The sun follows a simple arc that passes
// through the direction the mapper set, so the map's own hour looks as intended.
#include <math.h>
#include "rt_sun.h"

#define PI 3.14159265f
#define DEG (PI / 180.0f)

static float Smooth(float a, float b, float x) {
	float t = (x - a) / (b - a);

	t = t < 0 ? 0 : t > 1 ? 1 : t;
	return t * t * (3 - 2 * t);
}

static float Mix(float a, float b, float t) {
	return a + (b - a) * t;
}

static float MapElevation(const rtMapSun_t *map) {
	const float e = -map->pitch;

	return e < 5 ? 5 : e > 80 ? 80 : e;
}

static float NoonElevation(const rtMapSun_t *map) {
	const float e = MapElevation(map) + 10;

	return e < 60 ? 60 : e;
}

// The afternoon hour at which the arc is as high as the map's sun
float RT_MapHour(const rtMapSun_t *map) {
	return 18 - asinf(MapElevation(map) / NoonElevation(map)) * 12 / PI;
}

void RT_Lighting(const rtMapSun_t *map, float hour, rtLighting_t *out) {
	static const float horizon[3] = { 1.0f, 0.45f, 0.2f };
	static const float noon[3] = { 1.0f, 0.95f, 0.88f };
	static const float moon[3] = { 0.10f, 0.13f, 0.20f };
	static const float nightSky[3] = { 0.015f, 0.022f, 0.045f };
	const float mapElevation = MapElevation(map);
	float elevation, yaw, up, toNoon, day, twilight, sign;
	int i;

	hour = fmodf(hour, 24.0f);
	if (hour < 0)
		hour += 24;

	elevation = NoonElevation(map) * sinf(PI * (hour - 6) / 12);
	yaw = map->yaw - (hour - RT_MapHour(map)) * 15;		// clockwise seen from above
	sign = elevation >= 0 ? 1 : -1;						// the moon stands opposite

	out->dir[0] = sign * cosf(elevation * DEG) * cosf(yaw * DEG);
	out->dir[1] = sign * cosf(elevation * DEG) * sinf(yaw * DEG);
	out->dir[2] = sign * sinf(elevation * DEG);

	up = Smooth(0, mapElevation, elevation);
	toNoon = Smooth(mapElevation, NoonElevation(map), elevation);
	day = Smooth(0, 15, elevation);
	twilight = Smooth(-8, 12, elevation);

	for (i = 0; i < 3; i++) {
		const float sun = Mix(Mix(horizon[i], map->colour[i], up), noon[i], toNoon);

		out->sunColour[i] = elevation >= 0 ? sun * map->intensity * day
			: moon[i] * Smooth(0, 15, -elevation);
		out->skyColour[i] = Mix(nightSky[i], map->sky[i] * 0.6f, twilight);
	}

	out->lampScale = 1 - Smooth(-6, 6, elevation);
}

float RT_Exposure(float average, float lampScale) {
	const float plain = Mix(0.8f, 1.2f, lampScale);
	const float most = Mix(4.5f, 2.2f, lampScale);
	float e;

	if (average < 1e-4f)
		average = 1e-4f;
	// part of the way only, so a dim room still reads as dim
	e = plain * powf(RT_EXPOSURE_REFERENCE / average, 0.6f);
	return e < 0.4f ? 0.4f : e > most ? most : e;
}
