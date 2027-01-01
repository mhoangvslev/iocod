// The engine's forced respawn stays out of the way of the gametype script
#include "test.h"
#include "q_shared.h"
#include "g_respawn.h"

int main( void ) {
	// no script: after g_forcerespawn seconds
	CHECK( !G_ForceRespawnDue( qfalse, 20, 21000, 1000 ) );
	CHECK( G_ForceRespawnDue( qfalse, 20, 21001, 1000 ) );
	CHECK( !G_ForceRespawnDue( qfalse, 0, 100000, 1000 ) );
	// a script runs: never
	CHECK( !G_ForceRespawnDue( qtrue, 20, 100000, 1000 ) );
	// the gametype script counts deaths (self.deaths++); the engine adds none
	{
		int deaths = 0;

		G_EngineCountDeath( &deaths );
		CHECK( deaths == 0 );
	}
	return TEST_RESULT();
}
