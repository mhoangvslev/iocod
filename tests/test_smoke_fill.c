#include <math.h>

#include "test.h"
#include "../code/qcommon/bg_smokefill.h"

static smokeFill_t	fill;
static byte			density[SMOKEFILL_VOXELS];
static const vec3_t	ground = { 0, 0, 0 };

static float	wallX, doorHalf, corridorHalf, roomHalf;

static qboolean Solid( const vec3_t p ) {
	if ( p[2] < 0 ) {
		return qtrue;
	}
	// a wall across x, with a doorway 100 high
	if ( wallX && p[0] > wallX && p[0] < wallX + 8 && ( fabs( p[1] ) > doorHalf || p[2] > 100 ) ) {
		return qtrue;
	}
	if ( corridorHalf && ( fabs( p[1] ) > corridorHalf || p[2] > 100 ) ) {
		return qtrue;
	}
	return roomHalf && ( fabs( p[0] ) > roomHalf || fabs( p[1] ) > roomHalf || p[2] > roomHalf );
}

static qboolean Open( const vec3_t from, const vec3_t to ) {
	vec3_t	p;
	int		i, j;

	for ( i = 0; i <= 32; i++ ) {
		for ( j = 0; j < 3; j++ ) {
			p[j] = from[j] + ( to[j] - from[j] ) * i / 32.0f;
		}
		if ( Solid( p ) ) {
			return qfalse;
		}
	}
	return qtrue;
}

// the furthest the cloud gets along an axis, either way
static float Reach( int axis, float sign ) {
	vec3_t	centre;
	float	far = 0;
	int		i;

	for ( i = 0; i < fill.count; i++ ) {
		BG_SmokeFillCentre( &fill, fill.cells[i], centre );
		far = MAX( far, sign * centre[axis] );
	}
	return far;
}

static void Fill( float wall, float door, float corridor, float room ) {
	wallX = wall;
	doorHalf = door;
	corridorHalf = corridor;
	roomHalf = room;
	BG_SmokeFill( &fill, ground, SMOKEFILL_BUDGET, Open );
}

static void test_in_the_open_it_is_a_low_dome( void ) {
	Fill( 0, 0, 0, 0 );
	CHECK( fill.count == SMOKEFILL_BUDGET );
	CHECK( Reach( 0, 1 ) > 180 && Reach( 0, 1 ) < 300 );
	CHECK( Reach( 0, 1 ) == Reach( 0, -1 ) );
	CHECK( Reach( 2, 1 ) > 80 && Reach( 2, 1 ) < 180 );
	CHECK( Reach( 2, -1 ) == 0 );		// not into the ground
}

static void test_a_wall_stops_it( void ) {
	Fill( 100, -1, 0, 0 );
	CHECK( fill.count == SMOKEFILL_BUDGET );
	CHECK( Reach( 0, 1 ) < 100 );
	CHECK( Reach( 0, -1 ) > 200 );		// what it cannot have there it takes elsewhere
}

static void test_it_goes_through_a_doorway( void ) {
	Fill( 100, 40, 0, 0 );
	CHECK( Reach( 0, 1 ) > 150 );
}

static void test_a_corridor_carries_it_further( void ) {
	float	open;

	Fill( 0, 0, 0, 0 );
	open = Reach( 0, 1 );
	Fill( 0, 0, 50, 0 );
	CHECK( Reach( 0, 1 ) > open + 60 );
	CHECK( Reach( 1, 1 ) < 50 );
}

static void test_a_small_room_holds_it_all( void ) {
	Fill( 0, 0, 0, 80 );
	CHECK( fill.count > 0 && fill.count < SMOKEFILL_BUDGET );
	CHECK( Reach( 0, 1 ) <= 80 && Reach( 1, -1 ) <= 80 && Reach( 2, 1 ) <= 80 );
}

static int Cubes( int elapsed ) {
	int	i, n = 0;

	if ( !BG_SmokeFillDensity( &fill, elapsed, density ) ) {
		return 0;
	}
	for ( i = 0; i < SMOKEFILL_VOXELS; i++ ) {
		n += density[i] > 0;
	}
	return n;
}

static void test_it_spreads_and_goes( void ) {
	Fill( 0, 0, 0, 0 );
	CHECK( Cubes( -1 ) == 0 );
	CHECK( Cubes( 300 ) > 0 && Cubes( 300 ) < SMOKEFILL_BUDGET / 2 );
	CHECK( Cubes( SMOKEFILL_SPREAD ) == SMOKEFILL_BUDGET );
	CHECK( density[fill.cells[0]] == 255 );
	Cubes( ( SMOKEFILL_THINNING + SMOKEFILL_LIFE ) / 2 );
	CHECK( density[fill.cells[0]] > 0 && density[fill.cells[0]] < 200 );
	CHECK( Cubes( SMOKEFILL_LIFE ) == 0 );
}

// a shot along y, through the middle of the cloud, at the height of the cube it started in
static const vec3_t	shotFrom = { 0, -600, 12 }, shotTo = { 0, 600, 12 };

static void test_a_bullet_clears_the_cubes_it_goes_through( void ) {
	int	whole, holed, start;

	Fill( 0, 0, 0, 0 );
	start = fill.cells[0];
	whole = Cubes( 5000 );
	CHECK( BG_SmokeFillShoot( &fill, shotFrom, shotTo, 5000 ) > 10 );
	holed = Cubes( 5000 );
	CHECK( holed < whole - 10 && holed > whole - 60 );
	CHECK( density[start] == 0 );
	Cubes( 5000 + SMOKEFILL_HOLE_OPEN + SMOKEFILL_HOLE_CLOSE / 2 );
	CHECK( density[start] > 0 && density[start] < 255 );
	CHECK( Cubes( 5000 + SMOKEFILL_HOLE_OPEN + SMOKEFILL_HOLE_CLOSE ) == whole );
	CHECK( density[start] == 255 );
}

static void test_a_bullet_that_misses_clears_nothing( void ) {
	const vec3_t	from = { 600, -600, 12 }, to = { 600, 600, 12 }, shortOf = { 0, -400, 12 };

	Fill( 0, 0, 0, 0 );
	CHECK( BG_SmokeFillShoot( &fill, from, to, 5000 ) == 0 );
	CHECK( BG_SmokeFillShoot( &fill, shotFrom, shortOf, 5000 ) == 0 );
	CHECK( !BG_SmokeShotNear( ground, from, to ) );
	CHECK( !BG_SmokeShotNear( ground, shotFrom, shortOf ) );
	CHECK( BG_SmokeShotNear( ground, shotFrom, shotTo ) );
}

int main( void ) {
	test_a_bullet_clears_the_cubes_it_goes_through();
	test_a_bullet_that_misses_clears_nothing();
	test_in_the_open_it_is_a_low_dome();
	test_a_wall_stops_it();
	test_it_goes_through_a_doorway();
	test_a_corridor_carries_it_further();
	test_a_small_room_holds_it_all();
	test_it_spreads_and_goes();
	return TEST_RESULT();
}
