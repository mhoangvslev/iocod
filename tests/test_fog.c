// setCullFog and setExpFog turn into the fog string the renderer reads
#include "q_shared.h"
#include "test.h"

void G_FogString(qboolean exponential, const float *args, int numArgs, char *out, int outSize);

int main(void) {
	char out[128];
	const float cull[] = { 500, 5500, 0.5f, 0.25f, 0.75f, 0 };	// near far r g b seconds
	const float expFog[] = { 0.001f, 0.5f, 0.25f, 0.75f, 0 };	// density r g b seconds
	const float inverted[] = { 500, 100, 0.5f, 0.25f, 0.75f };

	G_FogString(qfalse, cull, 6, out, sizeof(out));
	CHECK(!strcmp(out, "1 500 5500 0.5 0.25 0.75"));

	G_FogString(qtrue, expFog, 5, out, sizeof(out));
	CHECK(!strcmp(out, "2 0.001 0 0.5 0.25 0.75"));

	G_FogString(qfalse, inverted, 5, out, sizeof(out));
	CHECK(out[0] == '\0');

	G_FogString(qfalse, cull, 4, out, sizeof(out));
	CHECK(out[0] == '\0');

	return TEST_RESULT();
}
