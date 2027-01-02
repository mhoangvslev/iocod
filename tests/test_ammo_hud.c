// the ammo counter, as the stock cgame writes and places it
#include "q_shared.h"
#include "bg_ammo_hud.h"
#include "test.h"

int main( void ) {
	ammoCounter_t	a;

	// a magazine: the rounds in it in two places, and the spare ones
	BG_AmmoCounter( qfalse, 5, 60, &a );
	CHECK( !strcmp( a.clip, " 5" ) && !strcmp( a.spare, "60" ) );
	// grenades and rocket launchers kept in the clip show one number
	BG_AmmoCounter( qtrue, 3, 0, &a );
	CHECK( !a.clip[0] && !strcmp( a.spare, "3" ) );
	// both stop at 999
	BG_AmmoCounter( qfalse, 1500, 1500, &a );
	CHECK( !strcmp( a.clip, "999" ) && !strcmp( a.spare, "999" ) );

	// in a box from 570 to 625: the clip at the left, the spare ending at the
	// right and the bar in the middle
	CHECK( BG_AmmoClipX( 570, 55 ) == 570 );
	CHECK( BG_AmmoSpareX( 570, 55, 11, qtrue ) == 614 );
	CHECK( BG_AmmoBarX( 570, 55, 3 ) == 596 );
	// one number alone is centred
	CHECK( BG_AmmoSpareX( 570, 55, 5, qfalse ) == 595 );
	return TEST_RESULT();
}
