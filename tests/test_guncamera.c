// On a map gun the gun's view is the whole view in first person only; seen from
// outside, the camera follows the player, starting from the gun and not the eye
#include "q_shared.h"
#include "cg_guncamera.h"
#include "test.h"

int main(void) {
	gunCamera_t camera;

	CG_GunCamera(qtrue, qfalse, 60, &camera);
	CHECK(camera.gunView);

	CG_GunCamera(qtrue, qtrue, 60, &camera);
	CHECK(!camera.gunView);
	CHECK(camera.lift == 0);		// already at tag_player

	CG_GunCamera(qfalse, qtrue, 60, &camera);
	CHECK(!camera.gunView);
	CHECK(camera.lift == 60);

	CG_GunCamera(qfalse, qfalse, 40, &camera);
	CHECK(!camera.gunView);
	CHECK(camera.lift == 40);
	return TEST_RESULT();
}
