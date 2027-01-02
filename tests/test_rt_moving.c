// What the ray tracer is told about moving things: smooth normals, and the light of effects
#include <math.h>
#include <string.h>
#include "rt_moving.h"
#include "test.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 0.02f)

static float Unpacked(uint32_t packed, int i) {
	const int byte = (int)((packed >> (i * 8)) & 255);

	return (float)(byte > 127 ? byte - 256 : byte) / 127.0f;
}

int main(void) {
	// a normal comes back as it went in
	const float normal[3] = { 0.6f, -0.8f, 0.0f };
	const uint32_t packed = RT_PackNormal(normal);

	CHECK(NEAR(Unpacked(packed, 0), 0.6f));
	CHECK(NEAR(Unpacked(packed, 1), -0.8f));
	CHECK(NEAR(Unpacked(packed, 2), 0.0f));

	// a fireball 64 units across lights from its middle, in its own colour, well past its size
	const float quad[4][3] = { { 0, -32, 68 }, { 0, 32, 68 }, { 0, 32, 132 }, { 0, -32, 132 } };
	const float orange[3] = { 0.4f, 0.2f, 0.05f };
	float light[8];

	CHECK(RT_GlowLight(quad, 4, orange, light));
	CHECK(NEAR(light[0], 0) && NEAR(light[1], 0) && NEAR(light[2], 100));
	CHECK(light[3] >= 200 && light[3] <= 600);
	CHECK(light[4] > light[5] && light[5] > light[6]);
	CHECK(light[4] <= 1.0f);

	// a spark and a picture that is nearly black give none
	const float spark[4][3] = { { 0, 0, 0 }, { 0, 2, 0 }, { 0, 2, 2 }, { 0, 0, 2 } };
	const float black[3] = { 0.002f, 0.002f, 0.002f };

	CHECK(!RT_GlowLight(spark, 4, orange, light));
	CHECK(!RT_GlowLight(quad, 4, black, light));

	// sprites of one explosion make one light, the brighter one's strength not their sum
	float list[2][8];
	int count = 0;
	const float a[8] = { 0, 0, 0, 300, 0.5f, 0.3f, 0.1f, 0 };
	const float b[8] = { 20, 0, 0, 400, 0.9f, 0.6f, 0.2f, 0 };
	const float far1[8] = { 1000, 0, 0, 100, 0.1f, 0.1f, 0.1f, 0 };
	const float far2[8] = { 2000, 0, 0, 500, 1.0f, 1.0f, 1.0f, 0 };

	RT_AddLight(list, &count, 2, a);
	RT_AddLight(list, &count, 2, b);
	CHECK(count == 1);
	CHECK(NEAR(list[0][3], 400) && NEAR(list[0][4], 0.9f));

	// a full list keeps the strongest
	RT_AddLight(list, &count, 2, far1);
	RT_AddLight(list, &count, 2, far2);
	CHECK(count == 2);
	CHECK(NEAR(list[0][0], 20) || NEAR(list[1][0], 20));
	CHECK(NEAR(list[0][0], 2000) || NEAR(list[1][0], 2000));
	return TEST_RESULT();
}
