// self shellshock(preset, seconds)
#include "g_local.h"
#include "test.h"
#include "g_scr_shock.h"

level_locals_t	level;
gentity_t		g_entities[MAX_GENTITIES];

static char sent[64];
static int sentTo, sends;

void trap_SendServerCommand( int clientNum, const char *text ) {
	sentTo = clientNum;
	Q_strncpyz( sent, text, sizeof( sent ) );
	sends++;
}

int main( void ) {
	gclient_t client;

	memset( &client, 0, sizeof( client ) );
	g_entities[3].client = &client;
	level.time = 1000;

	// the player is told which preset; the times travel in the player state
	G_ScrShock( &g_entities[3], "default_mp", 2.5f );
	CHECK( client.ps.shellshockDuration == 2500 && client.ps.shellshockTime == 3500 );
	CHECK( sends == 1 && sentTo == 3 && !strcmp( sent, "shock default_mp" ) );

	// a name that could not be a file name is not sent
	G_ScrShock( &g_entities[3], "a\"; quit", 1 );
	G_ScrShock( &g_entities[3], "", 1 );
	CHECK( sends == 1 );
	return TEST_RESULT();
}
