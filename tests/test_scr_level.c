// The map script runs before the gametype's, and setmodel reaches the clients
#include "test.h"

#include "../code/game/g_scr_level.h"

static char ran[64];

int gsc_call( gsc_Context *ctx, const char *file, const char *function, int nargs ) {
	Q_strcat( ran, sizeof( ran ), va( "%s:%s ", file, function ) );
	return GSC_OK;
}

int gsc_update( gsc_Context *ctx, float dt ) {
	return GSC_OK;
}

int G_ModelIndex( char *name ) {
	return 7;
}

int main( void ) {
	entityState_t s;

	// mp_foy's map script copies entities that the gametype script then deletes
	G_Scr_RunLevelMains( NULL, "map", qtrue, "gametype", qtrue );
	CHECK( !strcmp( ran, "map:main gametype:main " ) );

	ran[0] = 0;
	G_Scr_RunLevelMains( NULL, "map", qfalse, "gametype", qtrue );
	CHECK( !strcmp( ran, "gametype:main " ) );

	// a level script reads the player, so it waits for the first one, and runs once
	ran[0] = 0;
	G_Scr_HoldLevelMain( "level" );
	CHECK( ran[0] == 0 );
	G_Scr_RunHeldLevelMain( NULL );
	CHECK( !strcmp( ran, "level:main " ) );
	G_Scr_RunHeldLevelMain( NULL );
	CHECK( !strcmp( ran, "level:main " ) );

	// a new map forgets one still waiting
	ran[0] = 0;
	G_Scr_HoldLevelMain( "level" );
	G_Scr_HoldLevelMain( NULL );
	G_Scr_RunHeldLevelMain( NULL );
	CHECK( ran[0] == 0 );

	memset( &s, 0, sizeof( s ) );
	G_Scr_SetModelState( &s, qfalse, "xmodel/bunker" );
	CHECK( s.modelindex == 7 );

	// players draw their own model
	memset( &s, 0, sizeof( s ) );
	G_Scr_SetModelState( &s, qtrue, "xmodel/body" );
	CHECK( s.modelindex == 0 );

	return TEST_RESULT();
}
