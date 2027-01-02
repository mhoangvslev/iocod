#include "g_local.h"
#include "g_hud_send.h"

// A broadcast would also reach players who have not begun, who get every
// element when they do. In the frames that settle a map restart that is all of
// them, and the extra commands overflowed their command queues.
void G_HudSendToAll( const gclient_t *clients, int maxclients, const char *cmd ) {
	int i;

	for ( i = 0; i < maxclients; i++ ) {
		if ( clients[ i ].pers.connected == CON_CONNECTED ) {
			trap_SendServerCommand( i, cmd );
		}
	}
}

#define HUD_SENT_IDS	256

static struct {
	unsigned	hash;
	int			time;
} hudSent[ MAX_CLIENTS ][ HUD_SENT_IDS ];

static unsigned G_HudHash( const char *s ) {
	unsigned	hash = 2166136261u;

	while ( *s ) {
		hash = ( hash ^ (unsigned char)*s++ ) * 16777619u;
	}
	return hash;
}

void G_HudSendElement( int clientNum, int id, const char *cmd, int time ) {
	unsigned	hash;

	if ( clientNum >= 0 && clientNum < MAX_CLIENTS && id >= 0 && id < HUD_SENT_IDS ) {
		hash = G_HudHash( cmd );
		if ( hudSent[ clientNum ][ id ].hash == hash && hudSent[ clientNum ][ id ].time == time ) {
			return;
		}
		hudSent[ clientNum ][ id ].hash = hash;
		hudSent[ clientNum ][ id ].time = time;
	}
	trap_SendServerCommand( clientNum, cmd );
}

void G_HudForgetSent( void ) {
	memset( hudSent, 0, sizeof( hudSent ) );
}
