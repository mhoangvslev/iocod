// The ray tracing spike's time of day: the map's own sun at its own hour, and a day around it
#include <math.h>
#include "rt_sun.h"
#include "test.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 0.01f)

static float Brightness(const rtLighting_t *l) {
	int i;
	float sum = 0;

	for (i = 0; i < 3; i++)
		sum += l->sunColour[i] + l->skyColour[i];
	return sum;
}

int main(void) {
	// mp_carentan's worldspawn: "sundirection" "-45 210 0", a warm sun
	const rtMapSun_t map = { -45, 210, { 1.0f, 0.73f, 0.42f }, { 0.75f, 0.84f, 1.0f }, 1.5f };
	rtLighting_t own, noon, dawn, dusk, night, wrapped, prev, now;
	const float authored = RT_MapHour(&map);
	float h;
	int i;

	// At the map's hour the light is what the mapper set: pitch -45 looks up
	RT_Lighting(&map, authored, &own);
	CHECK(authored > 12 && authored < 18);
	CHECK(NEAR(own.dir[0], cosf(0.785398f) * cosf(3.665191f)));
	CHECK(NEAR(own.dir[1], cosf(0.785398f) * sinf(3.665191f)));
	CHECK(NEAR(own.dir[2], sinf(0.785398f)));
	CHECK(NEAR(own.sunColour[0], 1.5f) && NEAR(own.sunColour[2], 0.63f));
	CHECK(own.lampScale == 0);

	// A day: low at six and eighteen, highest at noon
	RT_Lighting(&map, 12, &noon);
	RT_Lighting(&map, 6, &dawn);
	RT_Lighting(&map, 18, &dusk);
	CHECK(noon.dir[2] > own.dir[2]);
	CHECK(fabsf(dawn.dir[2]) < 0.05f && fabsf(dusk.dir[2]) < 0.05f);

	// Midnight: the moon is above the horizon, it is much darker and the lamps are on
	RT_Lighting(&map, 0, &night);
	CHECK(night.dir[2] > 0);
	CHECK(night.lampScale == 1);
	CHECK(Brightness(&night) < Brightness(&noon) * 0.15f);

	RT_Lighting(&map, 36, &wrapped);
	CHECK(NEAR(wrapped.dir[2], noon.dir[2]));

	// Nothing jumps while the slider moves
	RT_Lighting(&map, 0, &prev);
	for (h = 0.05f; h <= 24.0f; h += 0.05f) {
		RT_Lighting(&map, h, &now);
		for (i = 0; i < 3; i++) {
			CHECK(fabsf(now.sunColour[i] - prev.sunColour[i]) < 0.15f);
			CHECK(fabsf(now.skyColour[i] - prev.skyColour[i]) < 0.15f);
		}
		CHECK(fabsf(now.lampScale - prev.lampScale) < 0.15f);
		prev = now;
	}

	// The eye adapts: dim places are brightened, but never all the way, and night stays night
	CHECK(NEAR(RT_Exposure(RT_EXPOSURE_REFERENCE, 0), 0.8f));
	CHECK(RT_Exposure(RT_EXPOSURE_REFERENCE / 10, 0) > 2.0f);
	CHECK(RT_Exposure(RT_EXPOSURE_REFERENCE / 10, 0) < 8.0f);		// less than the ten-fold it lost
	CHECK(RT_Exposure(RT_EXPOSURE_REFERENCE * 10, 0) < 0.8f);
	CHECK(RT_Exposure(0, 0) <= 6.0f);								// a black picture stays finite
	CHECK(RT_Exposure(0, 1) <= 3.0f);

	return TEST_RESULT();
}
