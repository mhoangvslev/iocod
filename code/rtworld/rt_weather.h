#ifndef RT_WEATHER_H
#define RT_WEATHER_H

#include "rt_sun.h"

// Clouds over the traced world: snow is how much, 0 to 1
void RT_Overcast( rtLighting_t *light, float snow );
// Whether two lights are close enough for the frames gathered under one to serve the other
int RT_NearLight(const float *a, const float *b, int count);

#endif
