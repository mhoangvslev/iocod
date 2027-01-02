#include <math.h>
#include <string.h>
#include "rt_moving.h"

#define GLOW_MIN_SIZE 8.0f		// sparks and specks give no light
#define GLOW_MIN_BRIGHT 0.02f
#define GLOW_MIN_REACH 96.0f
#define GLOW_MAX_REACH 600.0f

uint32_t RT_PackNormal(const float normal[3]) {
	uint32_t packed = 0;
	int i;

	for (i = 0; i < 3; i++) {
		const float v = normal[i] < -1 ? -1 : normal[i] > 1 ? 1 : normal[i];

		packed |= ((uint32_t)(int)lrintf(v * 127.0f) & 255u) << (i * 8);
	}
	return packed;
}

int RT_GlowLight(const float (*points)[3], int numPoints, const float colour[3], float light[8]) {
	float middle[3] = { 0, 0, 0 }, size = 0, bright, reach, scale;
	int i, k;

	if (numPoints < 3)
		return 0;
	for (i = 0; i < numPoints; i++)
		for (k = 0; k < 3; k++)
			middle[k] += points[i][k] / (float)numPoints;
	// half the width, whatever the shape: the corners' mean distance from the middle
	for (i = 0; i < numPoints; i++) {
		float d = 0;

		for (k = 0; k < 3; k++)
			d += (points[i][k] - middle[k]) * (points[i][k] - middle[k]);
		size += sqrtf(d) / (1.41421356f * (float)numPoints);
	}
	bright = colour[0] > colour[1] ? colour[0] : colour[1];
	bright = colour[2] > bright ? colour[2] : bright;
	if (size < GLOW_MIN_SIZE || bright < GLOW_MIN_BRIGHT)
		return 0;
	reach = size * 10.0f;
	reach = reach < GLOW_MIN_REACH ? GLOW_MIN_REACH : reach > GLOW_MAX_REACH ? GLOW_MAX_REACH : reach;
	// the pictures are mostly black around the glow, so their average understates it
	scale = (bright * 4.0f > 1.0f ? 1.0f : bright * 4.0f) / bright;
	memcpy(light, middle, sizeof(middle));
	light[3] = reach;
	for (k = 0; k < 3; k++)
		light[4 + k] = colour[k] * scale;
	light[7] = 0;
	return 1;
}

static float Strength(const float light[8]) {
	return light[3] * (light[4] + light[5] + light[6]);
}

void RT_AddLight(float (*list)[8], int *count, int max, const float light[8]) {
	int i, k, weakest = 0;

	for (i = 0; i < *count; i++) {
		float d = 0;

		for (k = 0; k < 3; k++)
			d += (list[i][k] - light[k]) * (list[i][k] - light[k]);
		if (d < list[i][3] * list[i][3] / 16.0f) {
			if (Strength(light) > Strength(list[i]))		// from where the most light is
				memcpy(list[i], light, 3 * sizeof(float));
			for (k = 3; k < 7; k++)
				if (light[k] > list[i][k])
					list[i][k] = light[k];
			return;
		}
		if (Strength(list[i]) < Strength(list[weakest]))
			weakest = i;
	}
	if (*count < max)
		memcpy(list[(*count)++], light, 8 * sizeof(float));
	else if (max && Strength(light) > Strength(list[weakest]))
		memcpy(list[weakest], light, 8 * sizeof(float));
}
