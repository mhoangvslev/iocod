// The ray tracer's time of day
#ifndef RT_SUN_H
#define RT_SUN_H

typedef struct {
	float pitch, yaw;		// worldspawn "sundirection", Quake angles: negative pitch looks up
	float colour[3];		// "suncolor"
	float sky[3];			// "sundiffusecolor"
	float intensity;		// "sunlight"
} rtMapSun_t;

typedef struct {
	float dir[3];			// towards the sun, or the moon at night
	float sunColour[3];
	float skyColour[3];
	float lampScale;		// 0 by day, 1 at night
} rtLighting_t;

float RT_MapHour(const rtMapSun_t *map);
void RT_Lighting(const rtMapSun_t *map, float hour, rtLighting_t *out);

// Average brightness at which a daylight picture is shown at the plain exposure
#define RT_EXPOSURE_REFERENCE 0.25f

float RT_Exposure(float average, float lampScale);

#endif
