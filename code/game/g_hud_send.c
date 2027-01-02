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
