// The gunner's clips and where they put the body, against retail's numbers
#include "q_shared.h"
#include "bg_public.h"
#include "bg_turret.h"
#include "bg_gunner.h"
#include "test.h"

// stand clips turn 45 to -45 in 15s, left to right; the rows sit at the stock heights
static qboolean Delta(const char *name, vec3_t offset, float *yaw) {
	static const char *columns[] = { "45left", "30left", "15left", "forward", "15right",
		"30right", "45right", "40left", "20left", "20right", "40right" };
	static const float yaws[] = { 45, 30, 15, 0, -15, -30, -45, 65, 45, 5, -15 };
	qboolean prone = strstr(name, "prone") != NULL;
	int i;

	for (i = 0; i < ARRAY_LEN(columns); i++) {
		if (strstr(name, va("_%s_", columns[i]))) {
			break;
		}
	}
	if (i == ARRAY_LEN(columns)) {
		return qfalse;
	}
	*yaw = prone && !strstr(name, "_forward_") ? yaws[i] : prone ? 25 : yaws[i];
	offset[0] = -12;
	offset[1] = 5;
	offset[2] = strstr(name, "_15up") ? (prone ? -18.57f : -55.41f) :
		strstr(name, "_level") ? (prone ? -10.62f : -47.46f) : (prone ? -2.72f : -39.57f);
	return qtrue;
}

static qboolean Near(float a, float b) {
	return fabs(a - b) < 0.05f;
}

static float Weight(const gunnerPose_t *pose, const char *name) {
	int i;

	for (i = 0; i < GUNNER_CLIPS; i++) {
		if (!strcmp(pose->name[i], name)) {
			return pose->weight[i];
		}
	}
	return 0;
}

int main(void) {
	gunnerPose_t pose;

	// straight ahead the stock formula sits between forward and 15left
	CHECK(BG_GunnerPose(TURRET_STAND, qfalse, 0, -47.46f, Delta, &pose));
	CHECK(Near(Weight(&pose, "pb_standMG42gunner_aim_forward_level"), 0.5f));
	CHECK(Near(Weight(&pose, "pb_standMG42gunner_aim_15left_level"), 0.5f));
	CHECK(Near(pose.yaw, 7.5f));
	CHECK(Near(pose.offset[0], -12) && Near(pose.offset[2], -47.46f));

	// turning the gun leaves the body facing the same way
	CHECK(BG_GunnerPose(TURRET_STAND, qfalse, 30, -47.46f, Delta, &pose));
	CHECK(Near(30 + pose.yaw, 7.5f));

	// half way between two rows' heights mixes them; past the ends holds
	CHECK(BG_GunnerPose(TURRET_STAND, qtrue, 0, -43.5f, Delta, &pose));
	CHECK(Near(Weight(&pose, "pb_standMG42gunner_fire_forward_level"), 0.25f));
	CHECK(Near(Weight(&pose, "pb_standMG42gunner_fire_forward_15down"), 0.25f));
	CHECK(BG_GunnerPose(TURRET_STAND, qfalse, 0, -90, Delta, &pose));
	CHECK(Near(Weight(&pose, "pb_standMG42gunner_aim_forward_15up"), 0.5f));
	CHECK(BG_GunnerPose(TURRET_STAND, qfalse, 90, 0, Delta, &pose));
	CHECK(Near(Weight(&pose, "pb_standMG42gunner_aim_45right_15down"), 1));

	// prone, and crouched guns use the standing clips
	CHECK(BG_GunnerPose(TURRET_PRONE, qfalse, 0, -10.62f, Delta, &pose));
	CHECK(Near(pose.yaw, 35));
	CHECK(BG_GunnerPose(TURRET_CROUCH, qfalse, 0, -47.46f, Delta, &pose));
	CHECK(strstr(pose.name[0], "standMG42") != NULL);
	return TEST_RESULT();
}
