#include "test.h"
#include "../code/client/cl_screen_router.h"

static int	draws, keys;
static char	lastDraw[64], lastKey[64];
static qboolean	works = qtrue;

static qboolean Draw(const char *name) {
	draws++;
	Q_strncpyz(lastDraw, name, sizeof(lastDraw));
	return works;
}

static qboolean Key(const char *name, int key, qboolean down) {
	keys++;
	Q_strncpyz(lastKey, name, sizeof(lastKey));
	return key == 'a' && down;
}

static const screenOverride_t over = { Draw, Key };
static const screenOverride_t drawOnly = { Draw, NULL };

int main(void) {
	int i;

	// with nothing registered every screen is stock's
	CHECK(!CL_ScreenDraw("scoreboard"));
	CHECK(!CL_ScreenKey("main", 'a', qtrue));

	CHECK(CL_ScreenRegister("team_americangerman", &over));
	CHECK(!CL_ScreenRegister("Team_AmericanGerman", &over));

	CHECK(CL_ScreenDraw("TEAM_americangerman"));
	CHECK(draws == 1 && !strcmp(lastDraw, "TEAM_americangerman"));
	CHECK(!CL_ScreenDraw("weapon_american"));
	CHECK(draws == 1);

	CHECK(CL_ScreenKey("team_americangerman", 'a', qtrue));
	CHECK(!CL_ScreenKey("team_americangerman", 'b', qtrue));
	CHECK(!CL_ScreenKey("main", 'a', qtrue));
	CHECK(keys == 2 && !strcmp(lastKey, "team_americangerman"));

	// an override that cannot draw leaves the screen to stock
	works = qfalse;
	CHECK(!CL_ScreenDraw("team_americangerman"));
	works = qtrue;

	CL_ScreenClear();
	CHECK(!CL_ScreenDraw("team_americangerman"));

	CHECK(CL_ScreenRegister("hud", &drawOnly));
	CHECK(CL_ScreenDraw("hud"));
	CHECK(!CL_ScreenKey("hud", 'a', qtrue));

	// there is room for every stock menu, which is under a hundred names
	CL_ScreenClear();
	CHECK(MAX_SCREEN_OVERRIDES >= 128);
	for (i = 0; i < MAX_SCREEN_OVERRIDES; i++) {
		CHECK(CL_ScreenRegister(va("screen%d", i), &over));
	}
	CHECK(!CL_ScreenRegister("one_too_many", &over));

	return TEST_RESULT();
}
