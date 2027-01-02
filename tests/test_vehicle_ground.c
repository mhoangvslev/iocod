// A parked tank or jeep lies along the ground under its wheels
#include <math.h>
#include "q_shared.h"
#include "g_vehicle_ground.h"
#include "test.h"

static float	slopeX, slopeY;		// the ground is z = 40 + slopeX x + slopeY y
static int		hits;				// how many traces still find it

void trap_Trace( trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask ) {
	float	z = 40 + slopeX * start[0] + slopeY * start[1];

	(void)passEntityNum;
	(void)contentMask;
	CHECK( !mins && !maxs && start[0] == end[0] && start[1] == end[1] );
	memset( tr, 0, sizeof( *tr ) );
	tr->fraction = 1.0f;
	if ( hits > 0 && start[2] >= z && end[2] < z ) {
		hits--;
		tr->fraction = ( start[2] - z ) / ( start[2] - end[2] );
	}
	VectorCopy( start, tr->endpos );
	tr->endpos[2] = start[2] + tr->fraction * ( end[2] - start[2] );
}

// a made-up jeep: wheels 60 ahead, 40 behind and 30 to each side
static xmBone_t	bones[5];

static void Jeep( void ) {
	static const float	at[4][2] = { { 60, 30 }, { 60, -30 }, { -40, 30 }, { -40, -30 } };
	static const char	*name[4] = { "tag_wheel_front_left", "tag_wheel_front_right",
							"tag_wheel_back_left", "tag_wheel_back_right" };
	int					i;

	memset( bones, 0, sizeof( bones ) );
	strcpy( bones[0].name, "tag_body" );
	bones[0].wTrans[2] = 30;
	for ( i = 0; i < 4; i++ ) {
		strcpy( bones[i + 1].name, name[i] );
		bones[i + 1].wTrans[0] = at[i][0];
		bones[i + 1].wTrans[1] = at[i][1];
	}
}

static void Fit( float yaw, vec3_t origin, vec3_t angles ) {
	VectorSet( origin, 100, 200, 90 );
	VectorSet( angles, 0, yaw, 0 );
	G_FitVehicleToGround( origin, angles, bones, 5, 5, 1 );
	CHECK( origin[0] == 100 && origin[1] == 200 && angles[YAW] == yaw );
}

// a made-up xmodel and its parts: the jeep's wheels, then filler where a real one
// carries its collision triangles, more of it than a whole read would take
static byte		model[300000], parts[1024];
static int		len;

static void U8( int v ) { parts[len++] = (byte)v; }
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

static void ModelFiles( void ) {
	int		i, k, modelLen;

	Jeep();
	U16( 0x0E );
	for ( i = 0; i < 6; i++ ) {
		F32( 0 );
	}
	F32( 100 ); Str( "jeep_lod0" );
	F32( 0 ); Str( "" );
	F32( 0 ); Str( "" );
	modelLen = len;
	memcpy( model, parts, modelLen );

	len = 0;
	U16( 0x0E );
	U16( 4 );		// bones with a parent
	U16( 1 );		// roots
	for ( i = 1; i < 5; i++ ) {
		U8( 0 );
		F32( bones[i].wTrans[0] ); F32( bones[i].wTrans[1] ); F32( 0 );
		U16( 0 ); U16( 0 ); U16( 0 );
	}
	for ( i = 0; i < 5; i++ ) {
		Str( bones[i].name );
		for ( k = 0; k < 6; k++ ) {
			F32( 0 );
		}
	}
	Stub_AddData( "xmodel/jeep", model, sizeof( model ) );
	Stub_AddData( "xmodelparts/jeep_lod0", parts, len );
}

static void FitsAModelReadFromItsFiles( void ) {
	vec3_t	origin, angles;

	ModelFiles();
	slopeX = 0.1f;
	hits = 100;
	VectorSet( origin, 100, 200, 90 );
	VectorSet( angles, 0, 0, 0 );
	G_FitVehicleModelToGround( origin, angles, "xmodel/jeep", 5, 1 );
	CHECK( fabs( angles[PITCH] + 5.71f ) < 0.05f && fabs( origin[2] - 50 ) < 0.05f );
}

int main( void ) {
	vec3_t	origin, angles;

	Jeep();

	// rising towards +x: the nose goes up, which is a negative pitch
	slopeX = 0.1f;
	hits = 100;
	Fit( 0, origin, angles );
	CHECK( fabs( angles[PITCH] + 5.71f ) < 0.05f && fabs( angles[ROLL] ) < 0.05f );
	CHECK( fabs( origin[2] - 50 ) < 0.05f );

	// the same ground under a jeep facing +y is on its right, which drops its left
	hits = 100;
	Fit( 90, origin, angles );
	CHECK( fabs( angles[PITCH] ) < 0.05f && fabs( angles[ROLL] + 5.71f ) < 0.05f );
	CHECK( fabs( origin[2] - 50 ) < 0.05f );

	// ground under two wheels only says nothing about a plane
	hits = 2;
	Fit( 0, origin, angles );
	CHECK( origin[2] == 90 && angles[PITCH] == 0 && angles[ROLL] == 0 );

	// neither does a model with no wheels
	hits = 100;
	VectorSet( origin, 100, 200, 90 );
	G_FitVehicleToGround( origin, angles, bones, 1, 5, 1 );
	CHECK( origin[2] == 90 );

	FitsAModelReadFromItsFiles();
	return TEST_RESULT();
}
