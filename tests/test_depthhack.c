// the view model has its own near plane: a recoiling gun comes closer to the
// eye than the world's near plane, and was cut open
#include "q_shared.h"
#include "../code/renderercommon/tr_projection.h"
#include "test.h"

// depth of a point straight ahead: inside the clip volume from -1 to 1
static float Depth( const float *m, float ahead ) {
	return ( m[10] * -ahead + m[14] ) / ahead;
}

int main( void ) {
	float	world[16] = { 0 }, gun[16];

	R_ProjectionDepth( world, 4, 2048 );
	CHECK( Depth( world, 2 ) < -1 );		// cut off
	CHECK( Depth( world, 5 ) > -1 );

	memcpy( gun, world, sizeof( gun ) );
	R_ProjectionDepth( gun, 0.1f, 2048 );
	CHECK( Depth( gun, 2 ) > -1 && Depth( gun, 2 ) < 1 );
	CHECK( Depth( gun, 0.2f ) > -1 );
	CHECK( Depth( gun, 0.05f ) < -1 );
	return TEST_RESULT();
}
