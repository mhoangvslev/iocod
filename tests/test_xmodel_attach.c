// Heads, gear and weapons take their place on an animated body
#include <math.h>
#include "q_shared.h"
#include "tr_xmodel.h"
#include "test.h"

static void Bone( xmBone_t *b, const char *name, int parent, float x, float y, float z ) {
	memset( b, 0, sizeof( *b ) );
	Q_strncpyz( b->name, name, sizeof( b->name ) );
	b->parent = parent;
	VectorSet( b->lTrans, x, y, z );
	b->lRot[0] = 1.0f;
}

static qboolean At( const xmBone_t *b, float x, float y, float z ) {
	return fabs( b->wTrans[0] - x ) < 0.01f && fabs( b->wTrans[1] - y ) < 0.01f
		&& fabs( b->wTrans[2] - z ) < 0.01f;
}

int main( void ) {
	xmBone_t	body[3], head[3], gun[2];
	const float	half = (float)sqrt( 0.5 );

	// the body as its animation left it: the head turned 90 degrees left
	Bone( &body[0], "bip01", -1, 0, 0, 40 );
	Bone( &body[1], "bip01 head", 0, 0, 0, 60 );
	Bone( &body[2], "tag_weapon_right", 0, 10, -5, 50 );
	VectorSet( body[0].wTrans, 0, 0, 40 );
	body[0].wRot[0] = 1.0f;
	VectorSet( body[1].wTrans, 1, 2, 60 );
	body[1].wRot[0] = half;
	body[1].wRot[3] = half;
	VectorSet( body[2].wTrans, 10, -5, 50 );
	body[2].wRot[0] = 1.0f;

	// merged by name: same place as the body's bone, its children follow it
	Bone( &head[0], "Bip01 Head", -1, 0, 0, 0 );
	Bone( &head[1], "jaw", 0, 3, 0, 0 );
	Bone( &head[2], "loose", -1, 1, 1, 1 );
	XModel_AttachBones( body, 3, head, 3, "" );
	CHECK( At( &head[0], 1, 2, 60 ) );
	CHECK( At( &head[1], 1, 5, 60 ) );
	// no bone of that name: left in model space
	CHECK( At( &head[2], 1, 1, 1 ) );

	// on a tag: the root goes to the tag whatever its name
	Bone( &gun[0], "bip01 head", -1, 0, 0, 0 );
	Bone( &gun[1], "tag_flash", 0, 20, 0, 0 );
	XModel_AttachBones( body, 3, gun, 2, "TAG_WEAPON_RIGHT" );
	CHECK( At( &gun[0], 10, -5, 50 ) );
	CHECK( At( &gun[1], 30, -5, 50 ) );

	// a tag the body does not have leaves the model where it was made
	XModel_AttachBones( body, 3, gun, 2, "tag_missing" );
	CHECK( At( &gun[1], 20, 0, 0 ) );

	return TEST_RESULT();
}
