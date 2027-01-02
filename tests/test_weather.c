// Snow that a map can turn on and off: the configstring, how far it has come at a time, and what
// it does to the ray-traced light
#include <math.h>
#include "q_shared.h"
#include "bg_weather.h"
#include "rt_weather.h"
#include "test.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 0.001f)

int main(void) {
	weather_t w, next;
	char text[MAX_STRING_CHARS];
	rtLighting_t clear = { { 0, 0, 1 }, { 2.0f, 1.5f, 1.0f }, { 0.2f, 0.3f, 0.6f } }, snow;

	// nothing said: clear
	BG_ParseWeather("", &w);
	CHECK(NEAR(BG_WeatherAmount(&w, 5000), 0));

	// snow coming over ten seconds from time 1000
	BG_ParseWeather("", &w);
	BG_ChangeWeather(&w, 1.0f, 1000, 10000);
	CHECK(NEAR(BG_WeatherAmount(&w, 0), 0));
	CHECK(NEAR(BG_WeatherAmount(&w, 6000), 0.5f));
	CHECK(NEAR(BG_WeatherAmount(&w, 90000), 1));

	// a client reads the same thing from the configstring
	BG_WeatherString(&w, text, sizeof(text));
	BG_ParseWeather(text, &next);
	CHECK(NEAR(BG_WeatherAmount(&next, 6000), 0.5f));

	// turned back halfway, it goes on from where it was
	BG_ChangeWeather(&w, 0.0f, 6000, 10000);
	CHECK(NEAR(BG_WeatherAmount(&w, 6000), 0.5f));
	CHECK(NEAR(BG_WeatherAmount(&w, 11000), 0.25f));
	CHECK(NEAR(BG_WeatherAmount(&w, 16000), 0));

	// no duration: at once
	BG_ChangeWeather(&w, 1.0f, 20000, 0);
	CHECK(NEAR(BG_WeatherAmount(&w, 20000), 1));

	// the names scripts and the server setting use
	CHECK(NEAR(BG_WeatherByName("snow"), 1) && NEAR(BG_WeatherByName("Clear"), 0));
	CHECK(BG_WeatherByName("custard") < 0);

	// fog: the map's own when clear, grey and close under snow, even on a map with none
	BG_WeatherFog("1 500 9000 0.2 0.2 0.2", 0, text, sizeof(text));
	CHECK(!strcmp(text, "1 500 9000 0.2 0.2 0.2"));
	BG_WeatherFog("1 500 9000 0.2 0.2 0.2", 1, text, sizeof(text));
	CHECK(!strcmp(text, "1 300 5000 0.6 0.64 0.7"));
	BG_WeatherFog("", 0, text, sizeof(text));
	CHECK(!text[0]);
	BG_WeatherFog("", 0.5f, text, sizeof(text));
	CHECK(text[0] == '1');

	{
		const vec3_t eye = { 100, -200, 60 }, nearby = { 101, -200, 60 };
		vec3_t a, b, c;
		int i, moved = 0;

		for (i = 0; i < 200; i++) {
			BG_SnowFlake(i, 5000, eye, a);
			BG_SnowFlake(i, 5100, eye, b);
			BG_SnowFlake(i, 5000, nearby, c);
			// stays in a box about the eye
			CHECK(fabsf(a[0] - eye[0]) <= SNOW_BOX / 2 && fabsf(a[1] - eye[1]) <= SNOW_BOX / 2);
			CHECK(a[2] - eye[2] <= SNOW_ABOVE && a[2] - eye[2] >= SNOW_ABOVE - SNOW_TALL);
			moved += b[2] < a[2];		// falling, but for those that just wrapped
			// a step of the eye does not drag the snow along
			CHECK(fabsf(c[0] - a[0]) < 0.01f || fabsf(c[0] - a[0]) > SNOW_BOX / 2);
		}
		CHECK(moved > 180);
	}

	// small changes of light, as weather coming on makes, keep the frames gathered so far
	{
		const float was[3] = { 1.0f, 0.5f, 0.2f }, little[3] = { 0.99f, 0.5f, 0.2f };
		const float much[3] = { 0.5f, 0.5f, 0.2f };

		CHECK(RT_NearLight(was, little, 3));
		CHECK(!RT_NearLight(was, much, 3));
	}

	// clear weather leaves the light alone
	snow = clear;
	RT_Overcast(&snow, 0);
	CHECK(NEAR(snow.sunColour[0], 2.0f) && NEAR(snow.skyColour[2], 0.6f));

	// under snow clouds the sun is nearly gone and the sky is grey
	RT_Overcast(&snow, 1);
	CHECK(snow.sunColour[0] < 0.4f);
	CHECK(snow.skyColour[2] - snow.skyColour[0] < 0.1f);
	CHECK(snow.skyColour[0] > clear.skyColour[0]);
	return TEST_RESULT();
}
