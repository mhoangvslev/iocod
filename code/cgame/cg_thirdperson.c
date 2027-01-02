#include "cg_thirdperson.h"

#define	FOCUS_DISTANCE	512

void CG_ThirdPersonCamera( const vec3_t eye, const vec3_t angles, float orbit, float range,
		vec3_t focus, vec3_t view ) {
	vec3_t	a, forward;
	float	pitch = AngleNormalize180( angles[PITCH] );

	VectorCopy( angles, a );
	a[PITCH] = pitch > 45 ? 45 : pitch;
	AngleVectors( a, forward, NULL, NULL );
	VectorMA( eye, FOCUS_DISTANCE, forward, focus );

	VectorSet( a, pitch * 0.5f, angles[YAW] - orbit, 0 );
	AngleVectors( a, forward, NULL, NULL );
	VectorMA( eye, -range, forward, view );
	view[2] += 8;
}
