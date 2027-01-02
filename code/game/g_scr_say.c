#include "g_local.h"
#include "g_scr_say.h"

void G_Say( gentity_t *ent, gentity_t *target, int mode, const char *chatText );

/*
================
G_ScrSay

sayAll and sayTeam: a chat line from a player, as a string key that \x15 tells
each client to translate.
================
*/
void G_ScrSay( gentity_t *ent, int mode, const char *message ) {
	if ( !ent || !ent->client || !message || !message[0] ) {
		return;
	}
	G_Say( ent, NULL, mode, va( "\x15%s", message ) );
}
