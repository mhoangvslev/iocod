// scaleOverTime() grows an element over its time, as the bomb's progress bar does
#include "../code/qcommon/q_shared.h"
#include "../code/game/g_hud_scale.h"
#include "test.h"

int main(void) {
	hudScale_t scale;
	int width = 0, height = 8, t, sends = 0;

	memset(&scale, 0, sizeof(scale));
	CHECK(!G_HudScaleStep(&scale, 1000, &width, &height));

	G_HudScaleStart(&scale, 1000, 5.0f, 0, 8, 200, 8);
	CHECK(!G_HudScaleStep(&scale, 1000, &width, &height));	// nothing has changed yet
	CHECK(!G_HudScaleStep(&scale, 1050, &width, &height));	// not every frame
	CHECK(G_HudScaleStep(&scale, 1100, &width, &height) && width == 4 && height == 8);
	CHECK(G_HudScaleStep(&scale, 3500, &width, &height) && width == 100);
	for (t = 3550; t <= 6500; t += 50) {
		sends += G_HudScaleStep(&scale, t, &width, &height);
	}
	CHECK(width == 200);				// ends on the size asked for
	CHECK(sends == 25);					// ten a second to the end, then none

	// no time: there at once
	G_HudScaleStart(&scale, 7000, 0.0f, 10, 8, 30, 4);
	CHECK(G_HudScaleStep(&scale, 7000, &width, &height) && width == 30 && height == 4);
	CHECK(!G_HudScaleStep(&scale, 7100, &width, &height));
	return TEST_RESULT();
}
