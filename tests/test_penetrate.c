// What a bullet goes through. Glass and players: read from the bullet code of
// the stock game module. Walls are iocod's own option.
#include <math.h>
#include "q_shared.h"
#include "g_penetrate.h"
#include "test.h"

enum { BRICK = 2, CONCRETE = 5, GLASS = 9, WOOD = 21 };

// a slab across the x axis, from 100 to 100 + thickness
static float	thickness;

static qboolean Solid( const vec3_t p ) {
	return p[0] > 100 && p[0] < 100 + thickness;
}

// the engine counts a point on a face as inside
static qboolean SolidWithFaces( const vec3_t p ) {
	return p[0] >= 100 && p[0] <= 100 + thickness;
}

static bulletPath_t Path( qboolean rifle, float power ) {
	bulletPath_t	path;

	memset( &path, 0, sizeof( path ) );
	VectorSet( path.dir, 1, 0, 0 );
	path.damage = 100;
	path.rifle = rifle;
	path.power = power;
	return path;
}

// hit at x = 100, the face looking back along the way the bullet came
static trace_t Hit( int contents, int material, int entity ) {
	trace_t	tr;

	memset( &tr, 0, sizeof( tr ) );
	tr.fraction = 0.5f;
	tr.contents = contents;
	tr.surfaceFlags = material << 20;
	tr.entityNum = entity;
	VectorSet( tr.endpos, 100, 0, 0 );
	VectorSet( tr.plane.normal, -1, 0, 0 );
	return tr;
}

static void GlassLetsEveryBulletThroughAtFullStrength( void ) {
	bulletPath_t	path = Path( qfalse, 0 );
	trace_t			tr = Hit( CONTENTS_COD_GLASS, GLASS, ENTITYNUM_WORLD );

	CHECK( G_BulletThrough( &path, &tr, qfalse, 80, Solid ) );
	CHECK( path.damage == 100 );
	CHECK( fabs( path.start[0] - 100.25f ) < 0.001f );
}

// stock steps 0.25 units along the face's normal, however the shot is angled
static void AnAngledShotStepsFurtherThroughGlass( void ) {
	bulletPath_t	path = Path( qfalse, 0 );
	trace_t			tr = Hit( CONTENTS_COD_GLASS, GLASS, ENTITYNUM_WORLD );

	VectorSet( path.dir, 0.5f, 0.8660254f, 0 );
	CHECK( G_BulletThrough( &path, &tr, qfalse, 80, Solid ) );
	CHECK( fabs( path.start[0] - 100.25f ) < 0.001f );
	CHECK( fabs( path.start[1] - 0.4330127f ) < 0.001f );
}

// half of what the first player took, range falloff included, is carried on
static void ARifleBulletGoesThroughAPlayerAtHalf( void ) {
	bulletPath_t	path = Path( qtrue, 0 );
	trace_t			tr = Hit( CONTENTS_BODY, 0, 3 );

	CHECK( G_BulletThrough( &path, &tr, qtrue, 75, Solid ) );
	CHECK( path.damage == 37 );
	CHECK( VectorCompare( path.start, tr.endpos ) );
}

static void OtherBulletsStopInAPlayer( void ) {
	bulletPath_t	path = Path( qfalse, 0 );
	trace_t			tr = Hit( CONTENTS_BODY, 0, 3 );

	CHECK( !G_BulletThrough( &path, &tr, qtrue, 75, Solid ) );
}

static void NothingGoesOnForever( void ) {
	bulletPath_t	path = Path( qfalse, 0 );
	trace_t			tr = Hit( CONTENTS_COD_GLASS, GLASS, ENTITYNUM_WORLD );
	int				times = 0;

	while ( times < 100 && G_BulletThrough( &path, &tr, qfalse, 80, Solid ) ) {
		times++;
	}
	CHECK( times == 12 );
}

static qboolean Wall( bulletPath_t *path, int material, float depth ) {
	trace_t	tr = Hit( CONTENTS_SOLID, material, ENTITYNUM_WORLD );

	thickness = depth;
	return G_BulletThrough( path, &tr, qfalse, 80, Solid );
}

static void WallsStopBulletsAsStockDoes( void ) {
	bulletPath_t	path = Path( qtrue, 0 );

	CHECK( !Wall( &path, WOOD, 4 ) );
}

// damage * (1 - depth * resistance / power) * 0.7, out of the far face
static void AWallCostsDamageByMaterialAndDepth( void ) {
	bulletPath_t	path = Path( qtrue, 21 );

	CHECK( Wall( &path, WOOD, 6 ) );
	CHECK( path.damage == 50 );
	CHECK( path.start[0] >= 106 && path.start[0] <= 107 );

	path = Path( qtrue, 21 );
	CHECK( Wall( &path, BRICK, 4 ) );
	CHECK( path.damage == 30 );
}

// depth is measured to within an eighth of a unit, not to the next whole one
static void AThinWallIsNotCountedThicker( void ) {
	bulletPath_t	path = Path( qtrue, 28 );
	trace_t			tr = Hit( CONTENTS_SOLID, WOOD, ENTITYNUM_WORLD );

	thickness = 4;
	CHECK( G_BulletThrough( &path, &tr, qfalse, 80, SolidWithFaces ) );
	CHECK( path.damage == 59 );		// 100 * (1 - 4.125 / 28) * 0.7
}

static void ThickAndHardWallsStop( void ) {
	bulletPath_t	path = Path( qtrue, 21 );

	CHECK( !Wall( &path, CONCRETE, 4 ) );		// costs 24
	CHECK( !Wall( &path, WOOD, 25 ) );			// deeper than wood is ever passed
	CHECK( !Wall( &path, GLASS, 4 ) );			// unbreakable glass
}

// ground and other shells with no inside
static void ASurfaceWithNothingBehindItStops( void ) {
	bulletPath_t	path = Path( qtrue, 21 );

	CHECK( !Wall( &path, WOOD, 0 ) );
}

static void OnlyTwoWalls( void ) {
	bulletPath_t	path = Path( qtrue, 21 );

	CHECK( Wall( &path, WOOD, 2 ) );
	CHECK( Wall( &path, WOOD, 2 ) );
	CHECK( !Wall( &path, WOOD, 2 ) );
}

static void PlayersAndEntitiesAreNotWalls( void ) {
	bulletPath_t	path = Path( qfalse, 21 );
	trace_t			tr = Hit( CONTENTS_SOLID, WOOD, 70 );

	thickness = 4;
	CHECK( !G_BulletThrough( &path, &tr, qfalse, 80, Solid ) );
}

static void PowerByWeapon( void ) {
	CHECK( G_BulletPower( "bullet", "pistol", qfalse, qfalse ) == 5 );
	CHECK( G_BulletPower( "bullet", "smg", qfalse, qfalse ) == 6 );
	CHECK( G_BulletPower( "bullet", "rifle", qfalse, qfalse ) == 14 );
	CHECK( G_BulletPower( "bullet", "rifle", qtrue, qfalse ) == 21 );
	CHECK( G_BulletPower( "bullet", "rifle", qtrue, qtrue ) == 28 );
	CHECK( G_BulletPower( "bullet", "lmg", qtrue, qfalse ) == 18 );
	CHECK( G_BulletPower( "bullet", "turret", qtrue, qfalse ) == 18 );
	CHECK( G_BulletPower( "bullet", "spread", qfalse, qfalse ) == 0 );
	CHECK( G_BulletPower( "projectile", "turret", qfalse, qfalse ) == 0 );
}

int main( void ) {
	GlassLetsEveryBulletThroughAtFullStrength();
	AnAngledShotStepsFurtherThroughGlass();
	ARifleBulletGoesThroughAPlayerAtHalf();
	OtherBulletsStopInAPlayer();
	NothingGoesOnForever();
	WallsStopBulletsAsStockDoes();
	AWallCostsDamageByMaterialAndDepth();
	AThinWallIsNotCountedThicker();
	ThickAndHardWallsStop();
	ASurfaceWithNothingBehindItStops();
	OnlyTwoWalls();
	PlayersAndEntitiesAreNotWalls();
	PowerByWeapon();
	return TEST_RESULT();
}
