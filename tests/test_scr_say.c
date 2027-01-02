// self sayTeam(&"KEY") and self sayAll(&"KEY"): the stock quick messages
#include "g_local.h"
#include "test.h"
#include "g_scr_say.h"

static char said[64];
static int saidMode, says;

void G_Say( gentity_t *ent, gentity_t *target, int mode, const char *chatText ) {
	(void)ent;
	CHECK( target == NULL );
	Q_strncpyz( said, chatText, sizeof( said ) );
	saidMode = mode;
	says++;
}

int main( void ) {
	gentity_t ent;
	gclient_t client;

	memset( &ent, 0, sizeof( ent ) );
	ent.client = &client;

	// marked so that each client translates it
	G_ScrSay( &ent, SAY_TEAM, "QUICKMESSAGE_FOLLOW_ME" );
	CHECK( says == 1 && saidMode == SAY_TEAM );
	CHECK( !strcmp( said, "\x15" "QUICKMESSAGE_FOLLOW_ME" ) );

	// not a player, or nothing to say
	ent.client = NULL;
	G_ScrSay( &ent, SAY_ALL, "X" );
	ent.client = &client;
	G_ScrSay( &ent, SAY_ALL, "" );
	CHECK( says == 1 );
	return TEST_RESULT();
}
