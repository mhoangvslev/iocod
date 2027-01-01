// Bullets against the boxes of a posed skeleton's bones
#include <math.h>
#include "q_shared.h"
#include "xpose.h"
#include "test.h"

// the retail priority maps: a pistol or automatic takes the nearest bone, a
// rifle the most dangerous one on its way
static const byte	nearest[19] = { 1, 3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3, 0 };
static const byte	rifle[19] = { 1, 9,9,9,8,7,6,6,6,6,5,5,4,4,4,4,3,3, 0 };

enum { NONE = 0, HEAD = 2, UPPER = 4, ARM = 8, GUN = 18 };

static xmBone_t		bones[4];
static xmBoneBox_t	boxes[4];

static void Box( int i, int parent, float x, float y, float z, float size, int cls ) {
	memset( &bones[i], 0, sizeof( bones[i] ) );
	bones[i].parent = parent;
	VectorSet( bones[i].wTrans, x, y, z );
	bones[i].wRot[0] = 1.0f;
	VectorSet( boxes[i].mins, -size, -size, -size );
	VectorSet( boxes[i].maxs, size, size, size );
	boxes[i].partClass = cls;
}

static xmHit_t Shot( int numBones, const byte *map, float y, float z ) {
	vec3_t	start = { -100, y, z }, end = { 100, y, z };
	xmHit_t	hit;

	XModel_ClearHit( &hit );
	XModel_TraceBones( bones, boxes, numBones, map, start, end, &hit );
	return hit;
}

static void HitsABoxAndMissesBesideIt( void ) {
	xmHit_t	hit;

	Box( 0, -1, 0, 0, 40, 5, UPPER );
	hit = Shot( 1, nearest, 0, 40 );
	CHECK( hit.bone == 0 && hit.hitLoc == UPPER );
	CHECK( fabs( hit.fraction - 0.475f ) < 0.001f );
	CHECK( Shot( 1, nearest, 6, 40 ).bone == -1 );
}

// an arm in front of the chest
static void PriorityDecidesBetweenBoxes( void ) {
	Box( 0, -1, 10, 0, 40, 5, UPPER );
	Box( 1, -1, -10, 0, 40, 3, ARM );
	CHECK( Shot( 2, nearest, 0, 40 ).hitLoc == ARM );
	CHECK( Shot( 2, rifle, 0, 40 ).hitLoc == UPPER );
}

// a finger or a buckle with no class of its own counts as what it hangs from;
// the weapon never stops a bullet
static void InheritsAClassAndSkipsTheGun( void ) {
	Box( 0, -1, 10, 0, 40, 5, HEAD );
	Box( 1, 0, -10, 0, 40, 3, NONE );
	CHECK( Shot( 2, nearest, 0, 40 ).bone == 1 );
	CHECK( Shot( 2, nearest, 0, 40 ).hitLoc == HEAD );
	Box( 1, -1, -10, 0, 40, 3, GUN );
	CHECK( Shot( 2, nearest, 0, 40 ).hitLoc == HEAD );
	// without a parent there is nothing to take a class from
	Box( 1, -1, -10, 0, 40, 3, NONE );
	CHECK( Shot( 2, nearest, 0, 40 ).bone == 0 );
}

// a bone with no volume is only a marker
static void IgnoresEmptyBoxes( void ) {
	Box( 0, -1, 0, 0, 40, 0, HEAD );
	CHECK( Shot( 1, nearest, 0, 40 ).bone == -1 );
}

static void FollowsTheBonesRotation( void ) {
	const float	half = (float)sqrt( 0.5 );

	// a long thin box lying along its x, turned to lie along y
	Box( 0, -1, 0, 0, 40, 1, UPPER );
	boxes[0].maxs[0] = 20;
	bones[0].wRot[0] = half;
	bones[0].wRot[3] = half;
	CHECK( Shot( 1, nearest, 15, 40 ).bone == 0 );
	CHECK( Shot( 1, nearest, -15, 40 ).bone == -1 );
}

int main( void ) {
	HitsABoxAndMissesBesideIt();
	PriorityDecidesBetweenBoxes();
	InheritsAClassAndSkipsTheGun();
	IgnoresEmptyBoxes();
	FollowsTheBonesRotation();
	return TEST_RESULT();
}
