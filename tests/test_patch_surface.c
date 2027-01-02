// The material of a CoD collision patch, from its header
#include "q_shared.h"
#include "qfiles.h"
#include "bg_public.h"
#include "test.h"

// what a collision patch of a material with these contents stops
static int Patch(int contentFlags) {
	dshader_t shader;

	memset(&shader, 0, sizeof(shader));
	shader.contentFlags = contentFlags;
	return CM_Cod1PatchContents(0x10000, &shader, 1);
}

static void Contents(void) {
	// a concrete pipe: bullets stop, a player walks into it past its own clip walls
	CHECK(!(Patch(0x2080) & MASK_PLAYERSOLID));
	CHECK(Patch(0x2080) & MASK_SHOT);
	CHECK(Patch(0x2080) & MASK_SOLID);	// blasts and sight
	// foliage
	CHECK(!(Patch(0x2082) & MASK_PLAYERSOLID));
	// barbed wire: marked non-solid, or clipping players only
	CHECK(!(Patch(0x20000000) & (MASK_PLAYERSOLID | MASK_SHOT)));
	CHECK(Patch(0x20030000) & MASK_PLAYERSOLID);
	CHECK(!(Patch(0x20030000) & MASK_SHOT));
	// a window pane stays solid to everything
	CHECK(Patch(0x10) & MASK_PLAYERSOLID);
	CHECK(Patch(0x10) & MASK_SHOT);
	// ordinary ground, and a broken map
	CHECK(Patch(CONTENTS_SOLID) == CONTENTS_SOLID);
	CHECK(CM_Cod1PatchContents(3, NULL, 0) == CONTENTS_SOLID);
}

int main(void) {
	dshader_t shaders[3];

	memset(shaders, 0, sizeof(shaders));
	shaders[1].surfaceFlags = 0x01300000;	// snow
	shaders[2].surfaceFlags = 0x01500000;	// wood

	// the low 16 bits index the materials, 0x10000 marks terrain
	CHECK(CM_Cod1PatchSurfaceFlags(0x10001, shaders, 3) == 0x01300000);
	CHECK(CM_Cod1PatchSurfaceFlags(2, shaders, 3) == 0x01500000);
	CHECK(CM_Cod1PatchSurfaceFlags(0x10000, shaders, 3) == 0);
	// a broken map
	CHECK(CM_Cod1PatchSurfaceFlags(3, shaders, 3) == 0);
	Contents();
	return TEST_RESULT();
}
