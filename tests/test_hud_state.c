#include "test.h"
#include "q_shared.h"
#include "bg_public.h"
#include "bg_hud_state.h"

int main(void) {
	playerState_t	ps;
	hudState_t		hud;

	memset(&ps, 0, sizeof(ps));
	ps.pm_type = PM_NORMAL;
	ps.stats[STAT_HEALTH] = 63;

	BG_HudState(&hud, &ps, qtrue, qfalse, 7, 40, "gfx/mode");
	CHECK(hud.health == 63);
	CHECK(hud.hasAmmo && !hud.clipOnly && hud.clip == 7 && hud.reserve == 40);
	CHECK(!strcmp(hud.modeIcon, "gfx/mode"));

	BG_HudState(&hud, &ps, qtrue, qtrue, 2, 0, "gfx/mode");
	CHECK(hud.hasAmmo && hud.clipOnly && hud.clip == 2);

	// empty hands keep the health and show no ammo
	BG_HudState(&hud, &ps, qfalse, qfalse, 7, 40, "gfx/mode");
	CHECK(hud.health == 63 && !hud.hasAmmo && hud.clip == 0);
	CHECK(!hud.modeIcon[0]);

	// so does a player who is not playing
	ps.pm_type = PM_DEAD;
	BG_HudState(&hud, &ps, qtrue, qfalse, 7, 40, "gfx/mode");
	CHECK(!hud.hasAmmo);

	BG_HudState(&hud, NULL, qtrue, qfalse, 7, 40, "gfx/mode");
	CHECK(hud.health == 0 && !hud.hasAmmo);

	return TEST_RESULT();
}
