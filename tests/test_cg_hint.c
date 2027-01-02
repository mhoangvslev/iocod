// the use prompt's place and fade, as the stock game has them
#include "test.h"
#include "q_shared.h"
#include "../cgame/cg_hint.h"

int main( void ) {
	float	icon[4], text[2];

	// the icon sits under the crosshair, the words just above it
	CG_HintLayout( qfalse, 100, 8, icon, text );
	CHECK( icon[0] == 300 && icon[1] == 325 && icon[2] == 40 && icon[3] == 40 );
	CHECK( text[0] == 270 && text[1] == 317 );
	// a long weapon's icon is twice as wide, still centred
	CG_HintLayout( qtrue, 0, 8, icon, text );
	CHECK( icon[0] == 280 && icon[2] == 80 );

	// it fades over 100 ms once there is nothing to use
	CHECK( CG_HintAlpha( 5000, 5000 ) == 1.0f );
	CHECK( CG_HintAlpha( 5050, 5000 ) == 0.5f );
	CHECK( CG_HintAlpha( 5100, 5000 ) == 0.0f );
	CHECK( CG_HintAlpha( 100, 0 ) == 0.0f );
	return TEST_RESULT();
}
