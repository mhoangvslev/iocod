// The material of a CoD collision patch, from its header
#include "q_shared.h"
#include "qfiles.h"
#include "test.h"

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
	return TEST_RESULT();
}
