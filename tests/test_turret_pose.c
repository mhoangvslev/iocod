// Aiming a gun's model: one bone turns, and what hangs from it goes along
#include <math.h>
#include "q_shared.h"
#include "xpose.h"
#include "test.h"

static xmBone_t bones[3];

static void Bone(int i, int parent, const char *name, float x, float z) {
	memset(&bones[i], 0, sizeof(bones[i]));
	bones[i].parent = parent;
	Q_strncpyz(bones[i].name, name, sizeof(bones[i].name));
	bones[i].lTrans[0] = x;
	bones[i].lTrans[2] = z;
	bones[i].lRot[0] = 1;
}

static qboolean At(int i, float x, float y, float z) {
	return fabs(bones[i].wTrans[0] - x) < 0.01f && fabs(bones[i].wTrans[1] - y) < 0.01f
		&& fabs(bones[i].wTrans[2] - z) < 0.01f;
}

static void Aim(float pitch, float yaw) {
	vec3_t angles;

	// a tripod, the pivot 40 up, the muzzle 30 ahead of it
	Bone(0, -1, "tag_origin", 0, 0);
	Bone(1, 0, "tag_aim", 0, 40);
	Bone(2, 1, "tag_flash", 30, 0);
	VectorSet(angles, pitch, yaw, 0);
	XModel_ComputeWorldBones(bones, 3);
	XModel_AimBone(bones, 3, "tag_aim", angles);
}

int main(void) {
	Aim(0, 0);
	CHECK(At(2, 30, 0, 40));
	Aim(0, 90);
	CHECK(At(0, 0, 0, 0) && At(1, 0, 0, 40) && At(2, 0, 30, 40));
	Aim(90, 0);		// straight down
	CHECK(At(2, 0, 0, 10));
	Aim(90, 90);
	CHECK(At(2, 0, 0, 10));
	return TEST_RESULT();
}
