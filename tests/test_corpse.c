// A dead player's body.  The stock game keeps it until its place among the
// eight bodies is needed again; cloneplayer sets nothing to remove it.
#include "q_shared.h"
#include "bg_public.h"
#include "g_corpse.h"
#include "test.h"

int main( void ) {
	CHECK( G_CorpseRemovalDelay() == 0 );	// never sinks
	CHECK( !G_CorpseTakesDamage( 0 ) );		// never gibbed either
	CHECK( !G_CorpseTakesDamage( -5 ) );
	return TEST_RESULT();
}
