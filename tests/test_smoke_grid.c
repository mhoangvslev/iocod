#include <math.h>

#include "test.h"
#include "../code/renderercommon/tr_smokegrid.h"

static smokeGrid_t grid;

static smokeBlob_t Blob( float x, float y, float z, float radius, float alpha ) {
	smokeBlob_t	blob;

	VectorSet( blob.origin, x, y, z );
	VectorSet( blob.rgb, 0.5f, 0.5f, 0.5f );
	blob.radius = radius;
	blob.alpha = alpha;
	return blob;
}

// what is hidden along a level line through (x, y, z) in the x direction
static float Across( float y, float z ) {
	vec3_t	from, to;

	VectorSet( from, -1000, y, z );
	VectorSet( to, 1000, y, z );
	return SmokeGrid_Opacity( &grid, from, to );
}

static void test_lone_puff_hides_as_much_as_its_sprite( void ) {
	smokeBlob_t	blob = Blob( 0, 0, 0, 100, 0.6f );

	CHECK( SmokeGrid_Build( &grid, &blob, 1 ) );
	CHECK( fabs( Across( 0, 0 ) - 0.6f ) < 0.05f );
}

static void test_nothing_outside_the_puff( void ) {
	smokeBlob_t	blob = Blob( 0, 0, 0, 100, 0.6f );

	SmokeGrid_Build( &grid, &blob, 1 );
	CHECK( Across( 110, 0 ) == 0 );
	CHECK( Across( 0, -110 ) == 0 );
	CHECK( Across( 80, 80 ) == 0 );		// the corner of the sprite's square
	CHECK( Across( 60, 0 ) > 0.2f );
}

// as two sprites drawn one over the other
static void test_puffs_in_a_row_add_up( void ) {
	smokeBlob_t	blobs[2];

	blobs[0] = Blob( -150, 0, 0, 100, 0.5f );
	blobs[1] = Blob( 150, 0, 0, 100, 0.5f );
	CHECK( SmokeGrid_Build( &grid, blobs, 2 ) );
	CHECK( fabs( Across( 0, 0 ) - 0.75f ) < 0.08f );
}

static void test_each_part_keeps_its_colour( void ) {
	smokeBlob_t	blobs[2];
	int			row;

	blobs[0] = Blob( -150, 0, 0, 100, 0.5f );
	blobs[1] = Blob( 150, 0, 0, 100, 0.5f );
	VectorSet( blobs[0].rgb, 1, 0, 0 );
	VectorSet( blobs[1].rgb, 0, 0, 1 );
	SmokeGrid_Build( &grid, blobs, 2 );
	row = SMOKE_GRID_XY * ( SMOKE_GRID_XY / 2 + SMOKE_GRID_XY * ( SMOKE_GRID_Z / 2 ) );
	CHECK( grid.voxels[row + SMOKE_GRID_XY / 5][0] == 255 );
	CHECK( grid.voxels[row + SMOKE_GRID_XY / 5][2] == 0 );
	CHECK( grid.voxels[row + SMOKE_GRID_XY * 4 / 5][2] == 255 );
}

static void test_empty( void ) {
	smokeBlob_t	blobs[2];

	blobs[0] = Blob( 0, 0, 0, 100, 0 );
	blobs[1] = Blob( 0, 0, 0, 0, 1 );
	CHECK( !SmokeGrid_Build( &grid, blobs, 2 ) );
	CHECK( !SmokeGrid_Build( &grid, blobs, 0 ) );
}

int main( void ) {
	test_lone_puff_hides_as_much_as_its_sprite();
	test_nothing_outside_the_puff();
	test_puffs_in_a_row_add_up();
	test_each_part_keeps_its_colour();
	test_empty();
	return TEST_RESULT();
}
