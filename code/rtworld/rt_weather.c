// Snow clouds: the sun barely comes through, and the light comes from a flat grey sky instead
#include "rt_weather.h"

#define SUN_LEFT 0.12f		// of the sun's light under a full cover of cloud
#define SUN_TO_SKY 0.3f		// of the sun's brightness, scattered over the sky

void RT_Overcast(rtLighting_t *light, float snow) {
	float sunGrey, skyGrey, grey;
	int i;

	sunGrey = 0.299f * light->sunColour[0] + 0.587f * light->sunColour[1] + 0.114f * light->sunColour[2];
	skyGrey = 0.299f * light->skyColour[0] + 0.587f * light->skyColour[1] + 0.114f * light->skyColour[2];
	grey = skyGrey + sunGrey * SUN_TO_SKY;
	for (i = 0; i < 3; i++) {
		light->sunColour[i] *= 1.0f - (1.0f - SUN_LEFT) * snow;
		light->skyColour[i] += (grey - light->skyColour[i]) * snow;
	}
}

#define NEAR_LIGHT 0.03f

int RT_NearLight(const float *a, const float *b, int count) {
	int i;

	for (i = 0; i < count; i++)
		if (a[i] - b[i] > NEAR_LIGHT || b[i] - a[i] > NEAR_LIGHT)
			return 0;
	return 1;
}
