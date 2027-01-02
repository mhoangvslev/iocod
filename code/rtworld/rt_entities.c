#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rt_entities.h"

// The next quoted string or brace; 0 at the end
static int Token(const char **text, char *out, size_t size) {
	const char *p = *text;
	size_t n = 0;

	while (*p && *p != '"' && *p != '{' && *p != '}')
		p++;
	if (!*p)
		return 0;
	if (*p == '"') {
		for (p++; *p && *p != '"'; p++)
			if (n + 1 < size)
				out[n++] = *p;
		if (*p)
			p++;
	} else {
		out[n++] = *p++;
	}
	out[n] = 0;
	*text = p;
	return 1;
}

static void Vector(const char *value, float *v) {
	sscanf(value, "%f %f %f", &v[0], &v[1], &v[2]);
}

int RT_ParseEntities(const char *text, rtMapSun_t *sun, float *lamps, int maxLamps) {
	static const rtMapSun_t plain = { -45, 0, { 1, 1, 1 }, { 0.7f, 0.8f, 1 }, 1 };
	char key[64], value[256], classname[64], direction[64], colour[64], sky[64], origin[64], tint[64];
	float sunlight, light;
	int count = 0;

	*sun = plain;
	while (Token(&text, key, sizeof(key))) {
		if (strcmp(key, "{"))
			continue;
		classname[0] = direction[0] = colour[0] = sky[0] = origin[0] = tint[0] = 0;
		sunlight = 1;
		light = 150;
		while (Token(&text, key, sizeof(key)) && strcmp(key, "}")) {
			if (!Token(&text, value, sizeof(value)))
				break;
			if (!strcmp(key, "classname"))
				snprintf(classname, sizeof(classname), "%.63s", value);
			else if (!strcmp(key, "sundirection"))
				snprintf(direction, sizeof(direction), "%.63s", value);
			else if (!strcmp(key, "suncolor"))
				snprintf(colour, sizeof(colour), "%.63s", value);
			else if (!strcmp(key, "sundiffusecolor"))
				snprintf(sky, sizeof(sky), "%.63s", value);
			else if (!strcmp(key, "sunlight"))
				sunlight = (float)atof(value);
			else if (!strcmp(key, "origin"))
				snprintf(origin, sizeof(origin), "%.63s", value);
			else if (!strcmp(key, "_color"))
				snprintf(tint, sizeof(tint), "%.63s", value);
			else if (!strcmp(key, "light"))
				light = (float)atof(value);
		}
		if (!strcmp(classname, "worldspawn")) {
			float angles[3] = { plain.pitch, plain.yaw, 0 };

			Vector(direction, angles);
			sun->pitch = angles[0];
			sun->yaw = angles[1];
			Vector(colour, sun->colour);
			Vector(sky, sun->sky);
			sun->intensity = sunlight;
		} else if (!strcmp(classname, "light") && count < maxLamps) {
			float *lamp = lamps + count++ * RT_LAMP_FLOATS;

			memset(lamp, 0, RT_LAMP_FLOATS * sizeof(*lamp));
			Vector(origin, lamp);
			lamp[3] = light * 2;
			lamp[4] = lamp[5] = lamp[6] = 1;
			Vector(tint, lamp + 4);
		}
	}
	return count;
}
