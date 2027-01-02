#include "g_local.h"
#include "g_scr_shock.h"

// the player state has no shellshock times in the other games
#ifdef STANDALONE
/*
================
G_ScrShock

shellshock: the times go in the player state, which slows the player, and the
player is told which preset of scripts/ to show it with.
================
*/
void G_ScrShock( gentity_t *ent, const char *preset, float seconds ) {
	const char	*c;

	if ( !ent || !ent->client ) {
		return;
	}
	if ( seconds < 0 ) {
		seconds = 0;
	}
	ent->client->ps.shellshockDuration = (int)( seconds * 1000 );
	ent->client->ps.shellshockTime = level.time + ent->client->ps.shellshockDuration;

	if ( !preset || !preset[0] ) {
		return;
	}
	for ( c = preset; *c; c++ ) {
		if ( !Q_isalpha( *c ) && !( *c >= '0' && *c <= '9' ) && *c != '_' ) {
			return;
		}
	}
	trap_SendServerCommand( ent - g_entities, va( "shock %s", preset ) );
}
#endif
