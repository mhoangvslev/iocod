// Heads, gear and weapons take their place on an animated body
#include <math.h>
#include "q_shared.h"
#include "xpose.h"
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

// a stand animation: the pelvis bent down 2, nothing else moved
static void Stand( qhandle_t anim, float frame, xmBone_t *bones, int numBones ) {
	VectorSet( bones[0].lTrans, -1, 2, -2 );
}

// animation 1 lifts every bone by 2, animation 2 by 10
static void Lift( qhandle_t anim, float frame, xmBone_t *bones, int numBones ) {
	int i;

	for ( i = 0; i < numBones; i++ ) {
		VectorSet( bones[i].lTrans, 0, 0, anim == 1 ? 2 : 10 );
	}
}

// crossfading: the legs and the torso each part of the way from their last one
static void BlendsTwoPoses( void ) {
	xmBone_t		bind[2], out[2];
	xmPosePart_t	legs = { 2, 0, 1, 0, 0.5f }, torso = { 2, 0, 1, 0, 0.25f };

	Bone( &bind[0], "bip01 pelvis", -1, 0, 0, 30 );
	Bone( &bind[1], "bip01 spine", 0, 0, 0, 5 );
	XModel_BlendedPlayerPose( bind, 2, Lift, &legs, &torso, out );
	CHECK( out[0].lTrans[2] == 36 );
	CHECK( out[1].lTrans[2] == 9 );
	CHECK( out[1].wTrans[2] == 45 );

	// done blending, the new animation alone
	legs.blend = torso.blend = 1.0f;
	XModel_BlendedPlayerPose( bind, 2, Lift, &legs, &torso, out );
	CHECK( out[0].lTrans[2] == 40 && out[1].lTrans[2] == 15 );
}

// a bone turned takes all that hangs from it round its joint
static void TurnsABone( void ) {
	xmBone_t	bones[3];
	vec3_t		angles = { 0, 90, 0 }, offset = { 1, 0, 0 };
	const char	*names[1] = { "back_up" };

	Bone( &bones[0], "pelvis", -1, 0, 0, 30 );
	Bone( &bones[1], "back_up", 0, 0, 0, 10 );
	Bone( &bones[2], "bip01 neck", 1, 5, 0, 0 );
	XModel_ComputeWorldBones( bones, 3 );
	XModel_TurnBones( bones, 3, names, (const vec3_t *)&angles, 1, vec3_origin );
	CHECK( At( &bones[0], 0, 0, 30 ) );
	CHECK( At( &bones[1], 0, 0, 40 ) );
	CHECK( At( &bones[2], 0, 5, 40 ) );

	// pitched down, what is ahead goes down; and the whole body can be moved
	XModel_ComputeWorldBones( bones, 3 );
	VectorSet( angles, 90, 0, 0 );
	XModel_TurnBones( bones, 3, names, (const vec3_t *)&angles, 1, offset );
	CHECK( At( &bones[0], 1, 0, 30 ) );
	CHECK( At( &bones[2], 1, 0, 35 ) );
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

	// an animation's translations are offsets from the bind pose, or the body sinks
	// to the waist: the pelvis of a standing player is 37 above the feet
	Bone( &body[0], "bip01 pelvis", -1, -3, 0, 37 );
	Bone( &body[1], "bip01 spine", 0, 0, 0, 1 );
	XModel_OffsetPose( body, 2, Stand, 1, 0.0f, head );
	CHECK( head[0].lTrans[0] == -4 && head[0].lTrans[1] == 2 && head[0].lTrans[2] == 35 );
	// a bone the animation does not move keeps its bind translation
	CHECK( head[1].lTrans[2] == 1 );

	// a torso animation over other legs: the spine and all that hangs from it
	Bone( &body[0], "bip01 pelvis", -1, 0, 0, 10 );
	Bone( &body[1], "Bip01 Spine", 0, 0, 0, 5 );
	Bone( &body[2], "bip01 neck", 1, 0, 0, 6 );
	Bone( &head[0], "bip01 pelvis", -1, 0, 0, 20 );
	Bone( &head[1], "bip01 spine", 0, 0, 0, 7 );
	Bone( &head[2], "bip01 neck", 1, 0, 0, 8 );
	head[2].lRot[0] = half;
	head[2].lRot[3] = half;
	XModel_MergeTorso( body, head, 3, "bip01 spine" );
	CHECK( body[0].lTrans[2] == 10 );
	CHECK( body[1].lTrans[2] == 7 );
	CHECK( body[2].lTrans[2] == 8 && body[2].lRot[3] == half );

	BlendsTwoPoses();
	TurnsABone();

	return TEST_RESULT();
}
