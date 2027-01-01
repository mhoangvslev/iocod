// Hip fire spread as the stock game grows and shrinks it (M1 Carbine numbers)
#include <math.h>
#include "test.h"
#include "q_shared.h"
#include "bg_spread_cod1.h"

#define NEAR(a, b) (fabs((a) - (b)) < 0.01)

static weaponDef_t carbine;

int main( void ) {
	aimSpread_t still, in;
	float       s;

	carbine.hipSpreadStandMin = 1.5f;
	carbine.hipSpreadDuckedMin = 1.3f;
	carbine.hipSpreadProneMin = 1.1f;
	carbine.hipSpreadMax = 5;
	carbine.hipSpreadDecayRate = 4;
	carbine.hipSpreadFireAdd = 0.7f;
	carbine.hipSpreadTurnAdd = 1;
	carbine.hipSpreadMoveAdd = 7;
	carbine.hipSpreadDuckedDecay = 1.5f;
	carbine.hipSpreadProneDecay = 2;
	carbine.adsSpread = 0.4f;
	carbine.adsSpreadDucked = 0.3f;

	memset( &still, 0, sizeof( still ) );
	still.frametime = 0.05f;

	// the scale runs 0..255; standing still it drops by decayRate a second
	CHECK( NEAR( BG_AimSpreadStep( &carbine, 255, &still ), 255 - 4 * 0.05 * 255 ) );
	CHECK( NEAR( BG_AimSpreadStep( &carbine, 10, &still ), 0 ) );

	// moving adds moveAdd a second, so it grows at 7 - 4
	in = still;
	in.moving = qtrue;
	CHECK( NEAR( BG_AimSpreadStep( &carbine, 100, &in ), 100 + 3 * 0.05 * 255 ) );
	CHECK( NEAR( BG_AimSpreadStep( &carbine, 250, &in ), 255 ) );

	// ducked and prone recover faster
	in = still;
	in.ducked = qtrue;
	CHECK( NEAR( BG_AimSpreadStep( &carbine, 255, &in ), 255 - 6 * 0.05 * 255 ) );
	in.prone = qtrue;
	CHECK( NEAR( BG_AimSpreadStep( &carbine, 255, &in ), 255 - 8 * 0.05 * 255 ) );

	// in the air: half the recovery and 2.56 more a second
	in = still;
	in.airborne = qtrue;
	CHECK( NEAR( BG_AimSpreadStep( &carbine, 100, &in ), 100 + ( 2.56 - 2 ) * 0.05 * 255 ) );

	// turning: turnAdd / 100 for each degree
	in = still;
	in.turnDelta = 30;
	CHECK( NEAR( BG_AimSpreadStep( &carbine, 100, &in ), 100 + ( 0.3 - 0.2 ) * 255 ) );

	// aiming down the sights nothing adds, it only recovers
	in.moving = qtrue;
	in.ads = qtrue;
	CHECK( NEAR( BG_AimSpreadStep( &carbine, 100, &in ), 100 - 0.2 * 255 ) );

	// a shot kicks it up, except down the sights
	CHECK( NEAR( BG_AimSpreadFire( &carbine, 0, qfalse ), 0.7 * 255 ) );
	CHECK( NEAR( BG_AimSpreadFire( &carbine, 200, qfalse ), 255 ) );
	CHECK( NEAR( BG_AimSpreadFire( &carbine, 100, qtrue ), 100 ) );

	// degrees: from the stance minimum to hipSpreadMax
	CHECK( NEAR( BG_AimSpread( &carbine, 0, qfalse, qfalse, qfalse ), 1.5 ) );
	CHECK( NEAR( BG_AimSpread( &carbine, 255, qfalse, qfalse, qfalse ), 5 ) );
	CHECK( NEAR( BG_AimSpread( &carbine, 127.5f, qfalse, qtrue, qfalse ), 3.15 ) );
	CHECK( NEAR( BG_AimSpread( &carbine, 0, qtrue, qfalse, qfalse ), 1.1 ) );
	s = BG_AimSpread( &carbine, 0, qfalse, qtrue, qtrue );
	CHECK( NEAR( s, 0.3 ) );
	CHECK( NEAR( BG_AimSpread( &carbine, 0, qtrue, qfalse, qtrue ), 0.4 ) );	// no prone value
	// no decay rate in the file: nothing builds up
	carbine.hipSpreadDecayRate = 0;
	in.ads = qfalse;
	s = BG_AimSpreadStep( &carbine, 200, &in );
	CHECK( NEAR( s, 0 ) );
	return TEST_RESULT();
}
