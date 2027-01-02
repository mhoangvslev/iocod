// The sun and lamps of a map, from its entity string
#include "rt_sun.h"

#define RT_LAMP_FLOATS 8		// position, radius, colour, padding: the shader's Lamp

// Fills sun from worldspawn and up to maxLamps lamps from the light entities; returns how many
int RT_ParseEntities(const char *text, rtMapSun_t *sun, float *lamps, int maxLamps);
