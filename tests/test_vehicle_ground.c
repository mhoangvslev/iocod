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
	return TEST_RESULT();
}
