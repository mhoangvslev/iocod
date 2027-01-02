#include "cg_gametype.h"

void trap_Cvar_Set( const char *var_name, const char *value );

// Tell the menus the server's gametype. A server running here shares the cvar:
// it holds a name such as "ctf", which a number would overwrite for the next restart.
void CG_SetGametypeCvar( int gametype, qboolean localServer ) {
	if ( !localServer ) {
		trap_Cvar_Set( "g_gametype", va( "%i", gametype ) );
	}
}
