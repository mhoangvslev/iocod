// Where retail UO 1.51's third person camera goes (cgame 0x3003F610)
#include "../code/cgame/cg_thirdperson.h"
#include "test.h"

static vec3_t eye = { 100, 200, 60 };

static qboolean Near(const vec3_t a, float x, float y, float z) {
	return fabs(a[0] - x) < 0.5f && fabs(a[1] - y) < 0.5f && fabs(a[2] - z) < 0.5f;
}

int main(void) {
	vec3_t angles = { 0, 0, 0 }, focus, view;

	CG_ThirdPersonCamera(eye, angles, 0, 120, focus, view);
	CHECK(Near(view, -20, 200, 68));
	CHECK(Near(focus, 612, 200, 60));

	// the angle swings the camera right round the eye
	CG_ThirdPersonCamera(eye, angles, 90, 120, focus, view);
	CHECK(Near(view, 100, 320, 68));
	CHECK(Near(focus, 612, 200, 60));
	CG_ThirdPersonCamera(eye, angles, 180, 120, focus, view);
	CHECK(Near(view, 220, 200, 68));

	// half the pitch for the camera, and the focus never more than 45 down
	angles[PITCH] = 60;
	CG_ThirdPersonCamera(eye, angles, 0, 120, focus, view);
	CHECK(Near(view, 100 - 120 * 0.866f, 200, 68 + 60));
	CHECK(Near(focus, 100 + 362.04f, 200, 60 - 362.04f));

	// a pitch given as 340 is 20 up
	angles[PITCH] = 340;
	CG_ThirdPersonCamera(eye, angles, 0, 120, focus, view);
	CHECK(view[2] < 68 && focus[2] > 60 && view[0] < 100);
	return TEST_RESULT();
}
