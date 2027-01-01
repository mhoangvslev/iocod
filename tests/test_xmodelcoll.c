// Collision with the triangles of an xmodel
#include <math.h>
#include <string.h>
#include "test.h"
#include "../code/qcommon/cm_xmodel.h"

#define SURFACE_CLIP_EPSILON 0.125f

static const vec3_t origin0 = { 0, 0, 0 };
static const vec3_t mins = { -15, -15, -24 }, maxs = { 15, 15, 32 };

static byte buf[1024];
static int len;

static void Put( const void *p, int n ) { memcpy( buf + len, p, n ); len += n; }
static void U16( int v ) { unsigned short s = v; Put( &s, 2 ); }
static void I32( int v ) { Put( &v, 4 ); }
static void F( float v ) { Put( &v, 4 ); }

// a floor at z = 10 over x, y in 0..100, x + y <= 100: plane, then the S and T axes
static void Surface( int contents ) {
	const float tri[12] = { 0, 0, 1, 10,  0.01f, 0, 0, 0,  0, 0.01f, 0, 0 };
	int i;

	I32( 1 );
	for ( i = 0; i < 12; i++ ) F( tri[i] );
	for ( i = 0; i < 6; i++ ) F( 0 );	// bounds
	I32( 0 );				// bone
	I32( contents );
	I32( 7 );				// surface flags
}

static void Build( void ) {
	int i;

	len = 0;
	U16( 14 );
	for ( i = 0; i < 6; i++ ) F( 0 );
	for ( i = 0; i < 3; i++ ) { F( 0 ); Put( "lod", i ? 1 : 4 ); if ( i ) buf[len - 1] = 0; }
	I32( 0 );
	I32( 2 );
	Surface( CONTENTS_SOLID );
	Surface( 0 );				// drawn only
}

static xmTri_t tris[4];
static xmColl_t model;

static trace_t Trace( const vec3_t org, float yaw, float x, float y, float z, float toZ ) {
	vec3_t angles = { 0, 0, 0 }, start, end;
	trace_t tr;

	angles[YAW] = yaw;
	VectorSet( start, x, y, z );
	VectorSet( end, x, y, toZ );
	memset( &tr, 0, sizeof( tr ) );
	tr.fraction = 1;
	XModelColl_Trace( &tr, &model, org, angles, start, mins, maxs, end, CONTENTS_SOLID );
	return tr;
}

int main( void ) {
	trace_t tr;
	vec3_t absmin, absmax, angles = { 0, 90, 0 }, org = { 1000, 0, 0 };

	Build();
	CHECK( XModelColl_Parse( buf, len, NULL, 0 ) == 1 );
	CHECK( XModelColl_Parse( buf, len, tris, 4 ) == 1 );
	CHECK( tris[0].contents == CONTENTS_SOLID && tris[0].surfaceFlags == 7 );
	CHECK( fabs( tris[0].v[1][0] - 100 ) < 0.01f && fabs( tris[0].v[2][1] - 100 ) < 0.01f );
	CHECK( fabs( tris[0].v[0][2] - 10 ) < 0.01f );
	CHECK( XModelColl_Parse( buf, 40, tris, 4 ) == 0 );	// cut short

	model.tris = tris;
	model.numTris = 1;
	VectorSet( model.mins, 0, 0, 10 );
	VectorSet( model.maxs, 100, 100, 10 );

	// falling: the box stops with its feet just above the floor
	tr = Trace( origin0, 0, 20, 20, 134, -66 );
	CHECK( tr.fraction < 1 && !tr.startsolid );
	CHECK( fabs( 134 - 200 * tr.fraction - ( 34 + SURFACE_CLIP_EPSILON ) ) < 0.01f );
	CHECK( tr.plane.normal[2] > 0.99f && tr.surfaceFlags == 7 && tr.contents == CONTENTS_SOLID );

	// past the corner, and past the long edge by more than the box
	CHECK( Trace( origin0, 0, 130, 20, 134, -66 ).fraction == 1 );
	CHECK( Trace( origin0, 0, 70, 70, 134, -66 ).fraction == 1 );
	CHECK( Trace( origin0, 0, 60, 60, 134, -66 ).fraction < 1 );

	// inside the floor
	tr = Trace( origin0, 0, 20, 20, 20, 20 );
	CHECK( tr.startsolid && tr.allsolid && tr.fraction == 0 );

	// placed and turned: yaw 90 takes model +x to world +y
	CHECK( Trace( org, 90, 950, 20, 134, -66 ).fraction < 1 );
	CHECK( Trace( org, 90, 1050, 20, 134, -66 ).fraction == 1 );

	XModelColl_Bounds( &model, org, angles, absmin, absmax );
	CHECK( fabs( absmin[0] - 900 ) < 0.01f && fabs( absmax[0] - 1000 ) < 0.01f );
	CHECK( fabs( absmin[1] ) < 0.01f && fabs( absmax[1] - 100 ) < 0.01f );

	return TEST_RESULT();
}
