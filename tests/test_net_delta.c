// What the network delta encoding must carry from one side to the other
#include "q_shared.h"
#include "qcommon.h"
#include "bg_public.h"
#include "test.h"

static byte data[MAX_MSGLEN];

static void AllButtonsArrive(void) {
	usercmd_t from = {0}, to = {0}, got = {0};
	msg_t msg;

	to.serverTime = 50;
	to.buttons = BUTTON_ATTACK | BUTTON_MELEE | BUTTON_ADS | BUTTON_LEAN_LEFT | BUTTON_LEAN_RIGHT | BUTTON_SPRINT;

	MSG_Init(&msg, data, sizeof(data));
	MSG_Bitstream(&msg);
	MSG_WriteDeltaUsercmdKey(&msg, 1234, &from, &to);
	MSG_BeginReading(&msg);
	MSG_ReadDeltaUsercmdKey(&msg, 1234, &from, &got);

	CHECK(got.serverTime == 50);
	CHECK(got.buttons == to.buttons);
}

static void MovementStateArrives(void) {
	static playerState_t from, to, got;
	msg_t msg;

	to.origin[0] = 128.5f;
	to.jumpOriginZ = 64.25f;
	to.jumpTime = 100000;
	to.leanf = -0.5f;
	to.landTime = 100050;
	to.landSlowdown = 0.5f;
	to.shellshockTime = 100100;
	to.shellshockDuration = 3000;
	to.pm_flags = PMF_PRONE | PMF_SPRINTING;
	to.sprintFatigue = 0.25f;
	to.lastSprintTime = 100200;

	MSG_Init(&msg, data, sizeof(data));
	MSG_Bitstream(&msg);
	MSG_WriteDeltaPlayerstate(&msg, &from, &to);
	MSG_BeginReading(&msg);
	MSG_ReadDeltaPlayerstate(&msg, &from, &got);

	CHECK(got.origin[0] == to.origin[0]);
	CHECK(got.jumpOriginZ == to.jumpOriginZ);
	CHECK(got.jumpTime == to.jumpTime);
	CHECK(got.leanf == to.leanf);
	CHECK(got.landTime == to.landTime);
	CHECK(got.landSlowdown == to.landSlowdown);
	CHECK(got.shellshockTime == to.shellshockTime);
	CHECK(got.shellshockDuration == to.shellshockDuration);
	CHECK(got.pm_flags == to.pm_flags);
	CHECK(got.sprintFatigue == to.sprintFatigue);
	CHECK(got.lastSprintTime == to.lastSprintTime);
}

int main(void) {
	AllButtonsArrive();
	MovementStateArrives();
	return TEST_RESULT();
}
