// The blob a dynamic light is drawn with, as the stock game builds it
#include "q_shared.h"
#include "surfaceflags.h"
#include "tr_dlight.h"
#include "test.h"
#include <math.h>

static byte image[DLIGHT_IMAGE_SIZE][DLIGHT_IMAGE_SIZE][4];

static int At(int x, int y) {
	return image[y][x][0];
}

// sort 3 is opaque, 4 a decal, 5 alpha tested, 9 blended
static void TestSurfaces(void) {
	CHECK(R_SurfaceTakesLights(3, 0, qtrue) && R_SurfaceTakesLights(4, 0, qtrue));
	CHECK(R_SurfaceTakesLights(5, 0, qtrue));
	CHECK(!R_SurfaceTakesLights(6, 0, qtrue) && !R_SurfaceTakesLights(9, 0, qtrue));
	CHECK(!R_SurfaceTakesLights(3, SURF_NODLIGHT, qtrue));
	CHECK(!R_SurfaceTakesLights(3, SURF_SKY, qtrue));
	// a terrain blend layer writes no depth: it is lit with the ground under it,
	// by the pass that comes after it
	CHECK(!R_SurfaceTakesLights(4, 0, qfalse));
}

// on a model the light is a point light, colour * radius^2/32 / distance^2,
// as strong as the surface faces it
static void TestVertex(void) {
	vec3_t	light = { 0, 0, 40 }, point = { 0, 0, 0 }, up = { 0, 0, 1 }, down = { 0, 0, -1 };
	vec3_t	side = { 30, 0, 0 }, color = { 1, 0.5f, 0.25f }, rgb;

	VectorClear(rgb);
	R_DlightVertex(rgb, point, up, light, color, 160);	// 800 / 1600
	CHECK(fabs(rgb[0] - 0.5f) < 0.001f && fabs(rgb[1] - 0.25f) < 0.001f);
	R_DlightVertex(rgb, point, down, light, color, 160);	// facing away: nothing more
	CHECK(fabs(rgb[0] - 0.5f) < 0.001f);
	VectorClear(rgb);
	R_DlightVertex(rgb, side, up, light, color, 160);	// 800 / 2500, at 4 of 5
	CHECK(fabs(rgb[0] - 0.256f) < 0.001f);
	R_DlightVertex(rgb, point, up, light, color, 1000);	// never over white
	CHECK(rgb[0] == 1 && rgb[1] == 1 && rgb[2] <= 1);
}

int main(void) {
	int x, y;

	TestSurfaces();
	TestVertex();

	R_DlightBlob(&image[0][0][0]);
	CHECK(DLIGHT_IMAGE_SIZE == 64);
	// full in the middle, nothing at the light's radius
	CHECK(At(31, 31) == 255 && At(32, 32) == 255);
	CHECK(At(0, 31) == 0 && At(63, 32) == 0 && At(0, 0) == 0);
	// half way out it is already down to a tenth: 255 * (1/(rr+0.1) - 1/1.1),
	// over the same at rr = 0.1124278 squared, for rr = (22.5^2 + 0.5^2) / 31.5^2
	CHECK(At(9, 31) == 23);
	CHECK(At(16, 31) > 55 && At(16, 31) < 68);	// rr = 0.24
	for (y = 0; y < DLIGHT_IMAGE_SIZE; y++) {
		for (x = 0; x < DLIGHT_IMAGE_SIZE; x++) {
			CHECK(image[y][x][1] == At(x, y) && image[y][x][2] == At(x, y));
			CHECK(image[y][x][3] == 255);
			CHECK(At(x, y) == At(y, x) && At(x, y) == At(DLIGHT_IMAGE_SIZE - 1 - x, y));
		}
	}
	return TEST_RESULT();
}
