// A HUD element for everyone is sent to the players who are in the game
#include "../code/game/g_local.h"
#include "../code/game/g_hud_send.h"
#include "test.h"

static int sent[4], broadcasts;

void trap_SendServerCommand(int clientNum, const char *text) {
	if (clientNum < 0) {
		broadcasts++;
	} else {
		sent[clientNum]++;
	}
}

static gclient_t clients[4];

int main(void) {
	clients[1].pers.connected = CON_CONNECTED;
	clients[2].pers.connected = CON_CONNECTING;
	clients[3].pers.connected = CON_CONNECTED;

	G_HudSendToAll(clients, 4, "scr_hud set 1");

	CHECK(broadcasts == 0);
	CHECK(sent[0] == 0);
	CHECK(sent[1] == 1);
	CHECK(sent[2] == 0);
	CHECK(sent[3] == 1);
	return TEST_RESULT();
}
