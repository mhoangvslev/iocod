// Aiming a gun's model: one bone turns, and what hangs from it goes along
#include <math.h>
#include "q_shared.h"
#include "xpose.h"
#include "test.h"

static xmBone_t bones[5];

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
	// as in the stock model, the mesh's bone hangs beside tag_aim, not below it
	Bone(3, 0, "tag_aim_animated", 0, 40);
	// and something of the mesh's below that
	Bone(4, 3, "tag_barrel", 20, 0);
	XModel_ComputeWorldBones(bones, 5);
	XModel_AimGun(bones, 5, angles);
}

// a jeep's machine gun: the base turns, the gun on it elevates, and the
// gunner's place under the base goes round too
static void CrewGun(float pitch, float yaw) {
	vec3_t angles;

	Bone(0, -1, "tag_origin", 0, 0);
	Bone(1, 0, "tag_secondary_base", -50, 40);
	Bone(2, 1, "tag_secondary_gun", 0, 20);
	Bone(3, 2, "tag_secondary_flash", 30, 0);
	Bone(4, 1, "tag_secondary_player", -20, -10);
	XModel_ComputeWorldBones(bones, 5);
	VectorSet(angles, pitch, yaw, 0);
	XModel_AimCrewGun(bones, 5, angles);
}

int main(void) {
	CrewGun(0, 0);
	CHECK(At(3, -20, 0, 60) && At(4, -70, 0, 30));
	CrewGun(0, 90);
	CHECK(At(1, -50, 0, 40) && At(3, -50, 30, 60) && At(4, -50, -20, 30));
	CrewGun(90, 0);		// straight down: the gunner stays where they are
	CHECK(At(3, -50, 0, 30) && At(4, -70, 0, 30));
	Aim(0, 0);
	CHECK(At(2, 30, 0, 40) && At(4, 20, 0, 40));
	Aim(0, 90);
	CHECK(At(0, 0, 0, 0) && At(1, 0, 0, 40) && At(2, 0, 30, 40));
	CHECK(At(3, 0, 0, 40) && At(4, 0, 20, 40));
	Aim(90, 0);		// straight down
	CHECK(At(2, 0, 0, 10));
	Aim(90, 90);
	CHECK(At(2, 0, 0, 10));
	return TEST_RESULT();
}
