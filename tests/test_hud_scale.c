// scaleOverTime: a HUD element's size on its way, as the capture bar's width
#include "q_shared.h"
#include "bg_hud.h"
#include "test.h"

int main( void ) {
	CHECK( BG_HudScale( 1, 151, 0, 10000 ) == 1 );
	CHECK( BG_HudScale( 1, 151, 5000, 10000 ) == 76 );
	CHECK( BG_HudScale( 1, 151, 12000, 10000 ) == 151 );
	CHECK( BG_HudScale( 100, 0, 2500, 10000 ) == 75 );
	CHECK( BG_HudScale( 1, 151, 5, 0 ) == 151 );		// no scaling asked for
	return TEST_RESULT();
}
