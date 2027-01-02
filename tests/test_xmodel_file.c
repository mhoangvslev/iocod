// xmodelparts and xanim files, as the renderer and the game module both read them
#include <math.h>
#include <stdlib.h>
#include "q_shared.h"
#include "xmodel_file.h"
#include "xanim_file.h"
#include "xpose.h"
#include "test.h"

static byte	file[1024];
static int	len;

static void U8( int v ) { file[len++] = (byte)v; }
static void U16( int v ) { U8( v ); U8( v >> 8 ); }
static void F32( float f ) {
	union { float f; unsigned int i; } u;

	u.f = f;
	U16( u.i & 0xffff );
	U16( u.i >> 16 );
}
static void Str( const char *s ) {
	do {
		U8( *s );
	} while ( *s++ );
}

// one root bone and a child ten units above it, turned half way round z
static void Parts( void ) {
	len = 0;
	U16( 0x0E );
	U16( 1 );		// bones with a parent
	U16( 1 );		// roots
	U8( 0 );
	F32( 0 ); F32( 0 ); F32( 10 );
	U16( 0 ); U16( 0 ); U16( 32767 );
	Str( "root" );
	F32( 0 ); F32( 0 ); F32( 0 ); F32( 0 ); F32( 0 ); F32( 0 );
	Str( "head" );
	F32( -1 ); F32( -2 ); F32( -3 ); F32( 4 ); F32( 5 ); F32( 6 );
	U8( 5 );		// part classification, one for each bone
	U8( 2 );
}

static void ReadsBonesBoundsAndClasses( void ) {
	xmBone_t		bones[4];
	xmBoneBox_t		boxes[4];

	Parts();
	CHECK( XModel_ReadParts( file, len, bones, boxes, 4 ) == 2 );
	CHECK( !strcmp( bones[0].name, "root" ) && bones[0].parent == -1 );
	CHECK( !strcmp( bones[1].name, "head" ) && bones[1].parent == 0 );
	CHECK( bones[1].wTrans[2] == 10.0f );
	CHECK( fabs( bones[1].wRot[3] - 1.0f ) < 0.001f );
	CHECK( boxes[1].mins[1] == -2.0f && boxes[1].maxs[2] == 6.0f );
	CHECK( boxes[0].partClass == 5 && boxes[1].partClass == 2 );
	// the renderer has no use for the boxes
	CHECK( XModel_ReadParts( file, len, bones, NULL, 4 ) == 2 );
}

static void RefusesAnotherVersionAndAShortFile( void ) {
	xmBone_t	bones[4];

	Parts();
	file[0] = 20;
	CHECK( XModel_ReadParts( file, len, bones, NULL, 4 ) < 0 );
	CHECK( XModel_ReadParts( file, 3, bones, NULL, 4 ) < 0 );
}

static void ReadsTheLodNames( void ) {
	char	names[XMODEL_MAX_LODS][MAX_QPATH];
	vec3_t	mins, maxs;
	xmR_t	r;
	int		i, numLods;

	len = 0;
	U16( 0x0E );
	for ( i = 0; i < 6; i++ ) {
		F32( (float)i );
	}
	F32( 100 ); Str( "body_lod0" );
	F32( 500 ); Str( "body_lod1" );
	F32( 0 ); Str( "" );
	xmR_init( &r, file, len );
	CHECK( XModel_ReadLods( &r, names, &numLods, mins, maxs ) );
	CHECK( numLods == 2 && !strcmp( names[0], "body_lod0" ) );
	CHECK( mins[2] == 2.0f && maxs[0] == 3.0f );
}

// a Flak 88's skeleton is saved with its turret turned; at rest it points ahead
static void RestsTheTurret( void ) {
	xmBone_t	bones[3];
	int			i;

	memset( bones, 0, sizeof( bones ) );
	strcpy( bones[0].name, "tag_body" );
	strcpy( bones[1].name, "tag_turret" );
	strcpy( bones[2].name, "tag_barrel" );
	for ( i = 0; i < 3; i++ ) {
		bones[i].parent = i - 1;
		bones[i].lRot[0] = 1;
	}
	bones[1].lRot[0] = 0.98f;
	bones[1].lRot[3] = -0.199f;
	bones[1].lTrans[2] = 40;
	bones[2].lTrans[0] = 100;
	XModel_ComputeWorldBones( bones, 3 );
	CHECK( bones[2].wTrans[1] < -30 );

	XModel_RestTurret( bones, 3 );
	CHECK( fabs( bones[2].wTrans[0] - 100 ) < 0.01f && fabs( bones[2].wTrans[1] ) < 0.01f );
	CHECK( fabs( bones[2].wTrans[2] - 40 ) < 0.01f );
	CHECK( bones[1].wRot[0] == 1 && bones[1].wRot[3] == 0 );

	// a model with no turret is left alone
	XModel_RestTurret( bones, 1 );
	CHECK( bones[0].lRot[0] == 1 );
}

// a vehicle's gun turns on tag_turret and elevates on tag_barrel
static void AimsAVehicleTurret( void ) {
	xmBone_t	bones[3];
	vec3_t		aim = { -30, 90, 0 };	// 30 up, 90 left
	int			i;

	memset( bones, 0, sizeof( bones ) );
	strcpy( bones[0].name, "tag_turret" );
	strcpy( bones[1].name, "tag_barrel" );
	strcpy( bones[2].name, "tag_flash" );
	for ( i = 0; i < 3; i++ ) {
		bones[i].parent = i - 1;
		bones[i].lRot[0] = 1;
	}
	bones[2].lTrans[0] = 100;
	XModel_ComputeWorldBones( bones, 3 );
	XModel_AimGun( bones, 3, aim );
	CHECK( fabs( bones[2].wTrans[0] ) < 0.1f );
	CHECK( fabs( bones[2].wTrans[1] - 86.6f ) < 0.1f );
	CHECK( fabs( bones[2].wTrans[2] - 50 ) < 0.1f );
}

static int	allocations;

static void *Alloc( int size ) { allocations++; return malloc( size ); }
static void Release( void *p ) { allocations--; free( p ); }

// one part with two translation keys, ten frames apart
static void Anim( void ) {
	len = 0;
	U16( 0x0E );
	U16( 11 );		// frames
	U16( 1 );		// parts
	U8( 0 );		// no loop, no delta
	U16( 30 );
	U8( 0 );		// flip flags
	U8( 0 );		// one-component rotation flags
	Str( "head" );
	U16( 0 );		// no rotation keys
	U16( 2 );
	U8( 0 ); U8( 10 );
	F32( 0 ); F32( 0 ); F32( 0 );
	F32( 20 ); F32( 0 ); F32( 0 );
	U8( 0 );		// no notes
}

static void ReadsAndEvaluatesAnAnimation( void ) {
	xmBone_t	bones[2];
	xaAnim_t	*anim;

	Anim();
	anim = XAnim_Read( file, len, Alloc, Release );
	CHECK( anim != NULL );
	CHECK( anim->numFrames == 11 && anim->framerate == 30 );
	memset( bones, 0, sizeof( bones ) );
	strcpy( bones[0].name, "root" );
	strcpy( bones[1].name, "Head" );
	bones[0].parent = -1;
	bones[1].parent = 0;
	bones[0].lRot[0] = bones[1].lRot[0] = 1.0f;
	XAnim_Eval( anim, 2.5f, bones, 2 );
	CHECK( fabs( bones[1].wTrans[0] - 5.0f ) < 0.01f );
	XAnim_Eval( anim, 50.0f, bones, 2 );
	CHECK( fabs( bones[1].wTrans[0] - 20.0f ) < 0.01f );
	XAnim_Free( anim, Release );
	CHECK( allocations == 0 );
}

// a gunner clip moves the whole body: the movement is kept, not applied
static void KeepsTheWholeBodysMovement( void ) {
	xaAnim_t	*anim;

	len = 0;
	U16( 0x0E );
	U16( 1 );
	U16( 1 );
	U8( 2 );		// delta
	U16( 30 );
	U16( 1 ); U16( 12540 );		// turned 45 degrees: sin 22.5 * 32767
	U16( 1 ); F32( -12 ); F32( 5 ); F32( -47 );
	U8( 0 );
	U8( 0 );
	Str( "head" );
	U16( 0 );
	U16( 0 );
	U8( 0 );
	anim = XAnim_Read( file, len, Alloc, Release );
	CHECK( anim != NULL );
	CHECK( fabs( anim->deltaYaw - 45.0f ) < 0.1f );
	CHECK( anim->deltaOffset[0] == -12 && anim->deltaOffset[1] == 5 && anim->deltaOffset[2] == -47 );
	XAnim_Free( anim, Release );
	CHECK( allocations == 0 );
}

// a gun's clips key tag_flash's place far from the model's: only their turning counts
static void KeepsTheModelsPlaces( void ) {
	xmBone_t	bind[2], bones[2];

	memset( bind, 0, sizeof( bind ) );
	bind[0].parent = -1;
	bind[1].parent = 0;
	bind[0].lRot[0] = bind[1].lRot[0] = 1;
	bind[1].lTrans[0] = 11;
	memcpy( bones, bind, sizeof( bones ) );
	bones[1].lTrans[0] = -1;					// as the clip wrote it
	bones[0].lRot[0] = 0; bones[0].lRot[3] = 1;	// turned half round
	XModel_KeepTranslations( bones, bind, 2 );
	CHECK( fabs( bones[1].wTrans[0] + 11.0f ) < 0.01f );
}

// the gunner's body is a mix of four clips
static void PoseHead( int anim, float frame, xmBone_t *bones, int numBones ) {
	bones[0].lTrans[0] = (float)anim;
}

static void MixesClipsByWeight( void ) {
	const int	anims[3] = { 4, 8, 100 };
	const float	frames[3] = { 0, 0, 0 }, weights[3] = { 0.25f, 0.75f, 0 };
	xmBone_t	bind[1], out[1];

	memset( bind, 0, sizeof( bind ) );
	bind[0].parent = -1;
	bind[0].lRot[0] = 1;
	XAnim_WeightedPose( bind, 1, PoseHead, anims, frames, weights, 3, out );
	CHECK( fabs( out[0].wTrans[0] - 7.0f ) < 0.01f );
}

// how far tag_origin travels says what speed the animation was made for
static void KeepsHowFarItTravels( void ) {
	xaAnim_t	*anim;

	len = 0;
	U16( 0x0E );
	U16( 11 );		// frames
	U16( 1 );		// parts
	U8( 2 );		// delta
	U16( 30 );
	U16( 0 );		// no turning
	U16( 2 );		// two places of tag_origin
	U8( 0 ); U8( 10 );
	F32( 1 ); F32( 2 ); F32( 0 );
	F32( 31 ); F32( 42 ); F32( 0 );
	U8( 0 );		// flip flags
	U8( 0 );		// one-component rotation flags
	Str( "head" );
	U16( 0 );
	U16( 0 );
	U8( 0 );		// no notes

	anim = XAnim_Read( file, len, Alloc, Release );
	CHECK( anim != NULL );
	CHECK( fabs( anim->distance - 50.0f ) < 0.01f );
	XAnim_Free( anim, Release );
	CHECK( allocations == 0 );

	Anim();
	anim = XAnim_Read( file, len, Alloc, Release );
	CHECK( anim->distance == 0.0f );
	XAnim_Free( anim, Release );
}

// the view model plays a weapon animation and an aiming one at once: where both
// move a bone the stock game shows the mean, else the one that does
static void MixesTwoAnimations( void ) {
	int				zero = 0;
	vec3_t			t1 = { 4, -2, -2 }, t2 = { 2, 4, 2 }, t3 = { 6, 0, 0 };
	xaPartAnim_t	baseParts[3] = { { "tag_torso" }, { "bolt" }, { "grip" } };
	xaPartAnim_t	overParts[3] = { { "tag_torso" }, { "sight" }, { "grip" } };
	xaAnim_t		base = { 1, 3, 30, 0, baseParts }, over = { 1, 3, 30, 0, overParts };
	xmBone_t		bones[4];
	int				i;

	memset( bones, 0, sizeof( bones ) );
	strcpy( bones[0].name, "tag_torso" );
	strcpy( bones[1].name, "bolt" );
	strcpy( bones[2].name, "sight" );
	strcpy( bones[3].name, "grip" );
	for ( i = 0; i < 4; i++ ) {
		bones[i].parent = -1;
		bones[i].lRot[0] = 1;
	}
	baseParts[0].transTrack = (xaTransTrack_t){ 1, &zero, &t1 };
	baseParts[1].transTrack = (xaTransTrack_t){ 1, &zero, &t3 };
	overParts[0].transTrack = (xaTransTrack_t){ 1, &zero, &t2 };
	overParts[1].transTrack = (xaTransTrack_t){ 1, &zero, &t3 };

	baseParts[2].transTrack = (xaTransTrack_t){ 1, &zero, &t3 };

	XAnim_EvalMixed( &base, 0, &over, 0, bones, 4 );
	CHECK( fabs( bones[0].wTrans[0] - 3 ) < 0.01f && fabs( bones[0].wTrans[1] - 1 ) < 0.01f
		&& fabs( bones[0].wTrans[2] ) < 0.01f );
	CHECK( fabs( bones[1].wTrans[0] - 6 ) < 0.01f );
	CHECK( fabs( bones[2].wTrans[0] - 6 ) < 0.01f );
	// one that only turns a bone still counts, as no movement
	CHECK( fabs( bones[3].wTrans[0] - 3 ) < 0.01f );
}

// into the idle pose the view model crossfades from where it was
static void BlendsFromAHeldPose( void ) {
	xmBone_t	from[1], to[1];

	memset( from, 0, sizeof( from ) );
	from[0].parent = -1;
	from[0].lRot[0] = 1;
	to[0] = from[0];
	VectorSet( from[0].lTrans, 4, 0, 0 );
	XModel_BlendPose( to, from, 1, 0.25f );
	CHECK( fabs( to[0].wTrans[0] - 3 ) < 0.01f );
	XModel_BlendPose( to, from, 1, 1.0f );
	CHECK( fabs( to[0].wTrans[0] - 3 ) < 0.01f );
}

int main( void ) {
	RestsTheTurret();
	AimsAVehicleTurret();
	BlendsFromAHeldPose();
	MixesTwoAnimations();
	ReadsBonesBoundsAndClasses();
	RefusesAnotherVersionAndAShortFile();
	ReadsTheLodNames();
	ReadsAndEvaluatesAnAnimation();
	KeepsTheWholeBodysMovement();
	MixesClipsByWeight();
	KeepsHowFarItTravels();
	KeepsTheModelsPlaces();
	return TEST_RESULT();
}
