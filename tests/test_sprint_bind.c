// A game whose defaults have no sprint key (Call of Duty without United Offensive) gets one
#include <string.h>

#include "q_shared.h"
#include "qcommon.h"
#include "keycodes.h"
#include "test.h"
#include "keys.h"

static char *binds[MAX_KEYS];

void Key_SetBinding( int keynum, const char *binding ) { binds[keynum] = (char *)binding; }
char *Key_GetBinding( int keynum ) { return binds[keynum]; }	// NULL when unbound, as the client's

int Key_GetKey( const char *binding ) {
	int i;

	for ( i = 0; i < MAX_KEYS; i++ ) {
		if ( binds[i] && !Q_stricmp( binds[i], binding ) ) {
			return i;
		}
	}
	return -1;
}

void CL_BindSprintIfMissing( void );

// an unbound key reads as NULL
static const char *Bound( int keynum ) {
	return binds[keynum] ? binds[keynum] : "";
}

int main( void ) {
	// Call of Duty: Shift is melee and nothing sprints
	binds[K_SHIFT] = "+melee";
	CL_BindSprintIfMissing();
	CHECK( !strcmp( Bound( K_ALT ), "+sprint" ) );
	CHECK( !strcmp( Bound( K_SHIFT ), "+melee" ) );

	// the player's own sprint key is enough
	memset( binds, 0, sizeof( binds ) );
	binds[K_SHIFT] = "+sprint";
	CL_BindSprintIfMissing();
	CHECK( !Bound( K_ALT )[0] );

	// a key in use is left alone
	memset( binds, 0, sizeof( binds ) );
	binds[K_ALT] = "+strafe";
	CL_BindSprintIfMissing();
	CHECK( !strcmp( Bound( K_ALT ), "+strafe" ) );
	CHECK( Key_GetKey( "+sprint" ) == -1 );

	return TEST_RESULT();
}
