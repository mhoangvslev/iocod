// A sprint key for game data whose defaults have none

#include "../qcommon/q_shared.h"
#include "../qcommon/qcommon.h"
#include "keycodes.h"
#include "keys.h"

/*
=================
CL_BindSprintIfMissing

Sprint comes from United Offensive and works with Call of Duty data too, whose
configs never bind it. Alt is United Offensive's key. A key that already does
something is left alone.
=================
*/
void CL_BindSprintIfMissing( void ) {
	const char *alt = Key_GetBinding( K_ALT );	// NULL when unbound

	if ( Key_GetKey( "+sprint" ) == -1 && ( !alt || !alt[0] ) ) {
		Key_SetBinding( K_ALT, "+sprint" );
	}
}
