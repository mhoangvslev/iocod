#include "test.h"
#include "../code/client/cl_screen_router.h"

static int	shown, hidden;
static char	lastShown[64], lastHidden[64];
static qboolean	works = qtrue;

static qboolean Show(const char *name) {
	shown++;
	Q_strncpyz(lastShown, name, sizeof(lastShown));
	return works;
}

static void Hide(const char *name) {
	hidden++;
	Q_strncpyz(lastHidden, name ? name : "(all)", sizeof(lastHidden));
}

static const screenOverride_t over = { Show, Hide };
static const screenOverride_t drawOnly = { Show, NULL };

int main(void) {
	int i;

	// with nothing registered every screen is stock's
	CHECK(!CL_ScreenShow("hud"));
	CHECK(!CL_ScreenCommand("openmenu", "team_americangerman"));
	CHECK(!CL_ScreenCommand("closemenu", ""));

	CHECK(CL_ScreenRegister("team_americangerman", &over));
	CHECK(!CL_ScreenRegister("Team_AmericanGerman", &over));

	CHECK(CL_ScreenCommand("OpenMenu", "TEAM_americangerman"));
	CHECK(shown == 1 && !strcmp(lastShown, "TEAM_americangerman"));
	CHECK(!CL_ScreenCommand("openmenu", "weapon_american"));
	CHECK(!CL_ScreenCommand("say", "team_americangerman"));
	CHECK(shown == 1);

	// closing reaches the override, and stock still closes its own menus
	CHECK(!CL_ScreenCommand("closemenu", "team_americangerman"));
	CHECK(hidden == 1 && !strcmp(lastHidden, "team_americangerman"));
	CHECK(!CL_ScreenCommand("closemenu", ""));
	CHECK(hidden == 2 && !strcmp(lastHidden, "(all)"));

	// an override that cannot show leaves the screen to stock
	works = qfalse;
	CHECK(!CL_ScreenCommand("openmenu", "team_americangerman"));
	CHECK(shown == 2);
	works = qtrue;

	CL_ScreenClear();
	CHECK(!CL_ScreenShow("team_americangerman"));

	CHECK(CL_ScreenRegister("hud", &drawOnly));
	CHECK(CL_ScreenShow("hud"));
	CHECK(!CL_ScreenCommand("closemenu", ""));

	CL_ScreenClear();
	for (i = 0; i < MAX_SCREEN_OVERRIDES; i++) {
		CHECK(CL_ScreenRegister(va("screen%d", i), &over));
	}
	CHECK(!CL_ScreenRegister("one_too_many", &over));

	return TEST_RESULT();
}
