// Model lighting on a made-up map: one split into two leafs, a sun and two lamps
#include <math.h>
#include <stdlib.h>

#include "../code/renderercommon/tr_modellight.h"
#include "test.h"

#define NEAR(a, b) (fabs((a) - (b)) < 0.001)
#define NEAR3(v, x, y, z) (NEAR((v)[0], x) && NEAR((v)[1], y) && NEAR((v)[2], z))

static float	planes[4] = { 1, 0, 0, 0 };			// x >= 0 is leaf 0, else leaf 1
static int		nodes[9] = { 0, -1, -2 };
static int		leafs[2][9];
static short	indices[16];
static byte		lights[3][ML_LIGHT_BYTES];
static byte		cache[ML_CACHE_BYTES];
static mlWorld_t world;

static int		traces;
static qboolean	blockSun, blockLamps;

static void Trace(mlTrace_t *tr, const vec3_t start, const vec3_t end) {
	float length = Distance(start, end);

	traces++;
	tr->startsolid = qfalse;
	tr->sky = qfalse;
	tr->fraction = 1;
	if (length > 10000 && end[2] > start[2]) {
		// towards the sky: sun and sky rays
		if (blockSun) tr->fraction = 0.5f;
	} else if (blockLamps && length > 60) {
		tr->fraction = 0.5f;
	}
}

static void PutLight(int i, int type, const float *color, const float *pos, const float *dir,
		float a, float b, float c, int e) {
	byte *l = lights[i];

	memset(l, 0, ML_LIGHT_BYTES);
	memcpy(l, &type, 4);
	memcpy(l + 4, color, 12);
	memcpy(l + 16, pos, 12);
	memcpy(l + 28, dir, 12);
	memcpy(l + 40, &a, 4);
	memcpy(l + 44, &b, 4);
	memcpy(l + 48, &c, 4);
	memcpy(l + 52, &e, 4);
}

// leaf 0 holds the first n of the lights, with the sky flag when asked
static void Setup(qboolean sky, int n, const short *list) {
	const float zero[3] = { 0 }, up[3] = { 0, 0, 1 };
	const float lamp[3] = { 1000, 500, 250 }, lampPos[3] = { 100, 16, 32 };
	const float down[3] = { 0, 0, 1 };		// a spot emits along -dir
	const float spotPos[3] = { 16, 16, 132 };
	mlKeys_t keys;
	int count = 0, i;

	memset(cache, 0, sizeof(cache));
	memset(leafs, 0, sizeof(leafs));
	blockSun = blockLamps = qfalse;
	traces = 0;

	if (sky) indices[count++] = -1;
	for (i = 0; i < n; i++) indices[count++] = list[i];
	leafs[0][0] = 5;
	leafs[0][7] = 0;
	leafs[0][8] = count;
	leafs[1][0] = -1;					// solid

	PutLight(0, 1, zero, zero, up, 0, 0, 0, 0);
	PutLight(1, 4, lamp, lampPos, zero, 0.5f, 100, 0, 0);
	PutLight(2, 7, lamp, spotPos, down, 1, 0, 0.9f, 2);

	memset(&world, 0, sizeof(world));
	world.planes = (byte *)planes;
	world.numPlanes = 1;
	world.nodes = (byte *)nodes;
	world.numNodes = 1;
	world.leafs = (byte *)leafs;
	world.numLeafs = 2;
	world.lightIndices = (byte *)indices;
	world.numLightIndices = count;
	world.lights = (byte *)lights;
	world.numLights = 3;
	world.cache = cache;
	world.trace = Trace;

	ML_DefaultKeys(&keys);
	ML_ParseKey(&keys, "ambient", "0.2");
	ML_ParseKey(&keys, "_color", "2 2 2");
	ML_ParseKey(&keys, "sunlight", "1.2");
	ML_ParseKey(&keys, "diffuseFraction", "0.4");
	ML_ParseKey(&keys, "suncolor", "1 0.5 0.5");
	ML_ParseKey(&keys, "sundiffusecolor", "0.5 0.5 1");
	ML_SetColors(&world, &keys);
}

static void Shade(const vec3_t point, float nx, float ny, float nz, vec3_t rgb) {
	mlSample_t sample;
	vec3_t normal;

	VectorSet(normal, nx, ny, nz);
	ML_Sample(&world, point, &sample);
	ML_Shade(&sample, point, normal, rgb);
}

int main(void) {
	const vec3_t p = { 16, 16, 32 };
	const short sunOnly[] = { 0 }, lampOnly[] = { 1 }, spotOnly[] = { 2 };
	mlKeys_t keys;
	vec3_t rgb;
	int before;

	// worldspawn: ambient is taken off the sun, the rest split between sun and sky
	Setup(qtrue, 1, sunOnly);
	CHECK(NEAR3(world.ambient, 0.2, 0.2, 0.2));
	CHECK(NEAR3(world.sun, 0.6, 0.3, 0.3));
	CHECK(NEAR3(world.sky, 0.2, 0.2, 0.4));

	// an old-style ambient is in bytes
	ML_DefaultKeys(&keys);
	ML_ParseKey(&keys, "ambient", "51");
	ML_ParseKey(&keys, "_color", "1 1 1");
	ML_SetColors(&world, &keys);
	CHECK(NEAR(world.ambient[0], 0.8));

	// open sun: up faces get sun and all of the sky, down faces half of the sky
	Setup(qtrue, 1, sunOnly);
	Shade(p, 0, 0, 1, rgb);
	CHECK(NEAR3(rgb, 1.0, 0.7, 0.9));
	Shade(p, 0, 0, -1, rgb);
	CHECK(NEAR3(rgb, 0.3, 0.3, 0.4));
	Shade(p, 1, 0, 0, rgb);
	CHECK(NEAR3(rgb, 0.35, 0.35, 0.5));

	// the corners are traced once and then come from the cache
	before = traces;
	Shade(p, 0, 0, 1, rgb);
	CHECK(before > 0 && traces == before);

	// in shade the sky still fills at a quarter
	Setup(qtrue, 1, sunOnly);
	blockSun = qtrue;
	Shade(p, 0, 0, 1, rgb);
	CHECK(NEAR3(rgb, 0.25, 0.25, 0.3));

	// indoors: a lamp, no sky
	Setup(qfalse, 1, lampOnly);
	Shade(p, 1, 0, 0, rgb);
	{
		// 84 units away: 1 / (100 + 0.5 * 84 * 84)
		float att = 1.0f / (100 + 0.5f * 84 * 84);

		CHECK(NEAR(rgb[0], 0.2 + 900 * att));
		CHECK(NEAR(rgb[1], 0.2 + 450 * att));
	}
	Shade(p, -1, 0, 0, rgb);
	CHECK(NEAR(rgb[0], 0.2 + 100.0f / (100 + 0.5f * 84 * 84)));

	// more than eight lights in a leaf: the sky is one light, from above
	{
		const short many[] = { 0, 1, 1, 1, 1, 1, 1, 1, 1 };

		Setup(qtrue, 9, many);
		blockLamps = qtrue;
		Shade(p, 1, 0, 0, rgb);
		CHECK(NEAR3(rgb, 0.3, 0.3, 0.4));
	}

	// a lamp behind a wall adds nothing
	Setup(qfalse, 1, lampOnly);
	blockLamps = qtrue;
	Shade(p, 1, 0, 0, rgb);
	CHECK(NEAR3(rgb, 0.2, 0.2, 0.2));

	// a spot light: inside its cone, and nothing at all outside it
	Setup(qfalse, 1, spotOnly);
	Shade(p, 0, 0, 1, rgb);
	CHECK(NEAR(rgb[0], 0.2 + 900.0f / 10000));
	{
		vec3_t aside = { 300, 16, 32 };
		mlSample_t sample;
		vec3_t normal = { 0, 0, 1 };

		ML_Sample(&world, p, &sample);
		ML_Shade(&sample, aside, normal, rgb);
		CHECK(NEAR3(rgb, 0.2, 0.2, 0.2));
	}

	// inside a wall there is only the sun and the sky
	Setup(qfalse, 1, lampOnly);
	{
		vec3_t inside = { -16, 16, 32 };

		Shade(inside, 0, 0, 1, rgb);
		CHECK(NEAR3(rgb, 1.0, 0.7, 0.9));
	}

	// a corner that is in the map's cache is not traced: nothing visible from any
	Setup(qfalse, 1, lampOnly);
	Shade(p, 1, 0, 0, rgb);
	{
		int slot;

		for (slot = 0; slot < ML_BUCKETS * ML_BUCKET_SLOTS; slot++) {
			byte *s = cache + slot * ML_SLOT_BYTES;

			if (s[4]) s[10] = s[11] = 0;
		}
	}
	before = traces;
	Shade(p, 1, 0, 0, rgb);
	CHECK(traces == before);
	CHECK(NEAR3(rgb, 0.2, 0.2, 0.2));

	// with overbright on, the screen doubles what is drawn: the vertex colour is halved
	{
		vec3_t			lit = { 1, 0.5f, 0 };
		unsigned short	color[4];

		ML_VertexColor(lit, 0.5f, color);
		CHECK(color[0] == 32767 && color[1] == 16383 && color[2] == 0 && color[3] == 65535);
		ML_VertexColor(lit, 1, color);
		CHECK(color[0] == 65535 && color[1] == 32767);
	}

	return TEST_RESULT();
}
