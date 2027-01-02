// Your own muzzle flash lights the world: the light of viewFlashEffect, at the
// gun's muzzle as it was last drawn, carried with the camera
#include "client.h"
#include "cl_flash.h"
#include "test.h"

refexport_t re;

static int		lights;
static vec3_t	lightOrigin, lightColor;
static float	lightRadius;

static void AddLight(const vec3_t origin, float radius, float r, float g, float b) {
	lights++;
	VectorCopy(origin, lightOrigin);
	lightRadius = radius;
	VectorSet(lightColor, r, g, b);
}

static int		rayTracing;

int Cvar_VariableIntegerValue(const char *name) {
	return !strcmp(name, "r_rayTracing") ? rayTracing : 0;
}

static qhandle_t Register(const char *name) {
	return 1;
}

void FS_FreeFile(void *buffer) {
}

static qboolean Near(const vec3_t a, float x, float y, float z) {
	return fabs(a[0] - x) < 0.01f && fabs(a[1] - y) < 0.01f && fabs(a[2] - z) < 0.01f;
}

int main(void) {
	vec3_t	camera = { 100, 0, 60 }, muzzle = { 130, -8, 52 };
	vec3_t	north[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
	// turned a quarter to the left
	vec3_t	west[3] = { { 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 } };
	vec3_t	moved = { 500, 500, 60 };

	re.AddLightToScene = AddLight;
	re.RegisterShader = Register;

	Stub_SetFile("fx/flash.efx", "Light\n{\nlife 100\norigin 10 0 0\n"
		"rgb\n{\nstart 1 0.5 0.25\n}\nsize\n{\nstart 200\n}\n}\n");
	CL_FlashClear();
	CL_FlashMuzzle(muzzle, north, camera, north, 1000);
	CL_FlashLights(camera, north, 1000);
	CHECK(lights == 0);		// nothing fired

	CL_FlashFire("flash", 1000);
	CL_FlashLights(camera, north, 1010);
	CHECK(lights == 1);
	CHECK(Near(lightOrigin, 140, -8, 52));
	CHECK(lightRadius == 200);
	CHECK(Near(lightColor, 1, 0.5f, 0.25f));

	// the world may be drawn from elsewhere than where the gun was last posed
	lights = 0;
	CL_FlashLights(moved, west, 1020);
	CHECK(lights == 1 && Near(lightOrigin, 508, 540, 52));

	// ray tracing lights with the shot itself: the stock light stays off
	lights = 0;
	rayTracing = 1;
	CL_FlashLights(camera, north, 1030);
	CHECK(lights == 0);
	rayTracing = 0;

	// over when its life is
	lights = 0;
	CL_FlashLights(camera, north, 1101);
	CHECK(lights == 0);

	// no gun drawn for a while (third person, a scope): no light in front of the camera
	CL_FlashFire("flash", 5000);
	CL_FlashLights(camera, north, 5010);
	CHECK(lights == 0);
	return TEST_RESULT();
}
