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

	memset( &s, 0, sizeof( s ) );
	G_Scr_SetModelState( &s, qfalse, "xmodel/bunker" );
	CHECK( s.modelindex == 7 );

	// players draw their own model
	memset( &s, 0, sizeof( s ) );
	G_Scr_SetModelState( &s, qtrue, "xmodel/body" );
	CHECK( s.modelindex == 0 );

	return TEST_RESULT();
}
