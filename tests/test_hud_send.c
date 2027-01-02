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

	// beginning sends each element twice in one frame
	memset(sent, 0, sizeof(sent));
	G_HudSendElement(1, 5, "scr_hud set 5 a", 100);
	G_HudSendElement(1, 5, "scr_hud set 5 a", 100);
	CHECK(sent[1] == 1);
	G_HudSendElement(3, 5, "scr_hud set 5 a", 100);
	CHECK(sent[3] == 1);
	G_HudSendElement(1, 5, "scr_hud set 5 b", 100);
	G_HudSendElement(1, 5, "scr_hud set 5 a", 100);
	CHECK(sent[1] == 3);
	// later it is sent again, as a client may have lost it
	G_HudSendElement(1, 5, "scr_hud set 5 a", 200);
	CHECK(sent[1] == 4);
	// after a delete or reset the same command is news
	G_HudForgetSent();
	G_HudSendElement(1, 5, "scr_hud set 5 a", 200);
	CHECK(sent[1] == 5);
	return TEST_RESULT();
}
