// The ray-traced world's sun and lamps, read from a map's entity string
#include <math.h>
#include <string.h>
#include "rt_entities.h"
#include "test.h"

int main(void) {
	const char *entities =
		"{\n\"classname\" \"worldspawn\"\n\"sundirection\" \"-45 210 0\"\n\"suncolor\" \"1 0.5 0.25\"\n"
		"\"sunlight\" \"1.5\"\n}\n"
		"{\n\"classname\" \"light\"\n\"origin\" \"1 2 3\"\n\"light\" \"100\"\n\"_color\" \"1 0 0\"\n}\n"
		"{\n\"origin\" \"4 5 6\"\n\"classname\" \"light\"\n}\n"
		"{\n\"classname\" \"info_null\"\n}\n";
	rtMapSun_t sun;
	float lamps[2 * RT_LAMP_FLOATS];
	int count;

	count = RT_ParseEntities(entities, &sun, lamps, 2);
	CHECK(sun.pitch == -45 && sun.yaw == 210);
	CHECK(sun.colour[1] == 0.5f && sun.intensity == 1.5f);
	CHECK(sun.sky[0] == 0.7f && sun.sky[2] == 1);		// not given: the default
	CHECK(count == 2);
	// position, radius (twice "light"), colour
	CHECK(lamps[0] == 1 && lamps[2] == 3 && lamps[3] == 200 && lamps[4] == 1 && lamps[5] == 0);
	CHECK(lamps[8] == 4 && lamps[11] == 300 && lamps[13] == 1);

	CHECK(RT_ParseEntities(entities, &sun, lamps, 1) == 1);
	// a map that says nothing still has a sun
	CHECK(RT_ParseEntities("", &sun, lamps, 2) == 0);
	CHECK(sun.pitch == -45 && sun.intensity == 1);
	return TEST_RESULT();
}
