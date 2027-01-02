#include "cg_tracer.h"

qboolean CG_TracerSegment( const vec3_t muzzle, const vec3_t end, float length, float speed,
		int msec, vec3_t from, vec3_t to ) {
	vec3_t	dir;
	float	shot, start = speed * msec * 0.001f;

	VectorSubtract( end, muzzle, dir );
	shot = VectorNormalize( dir );
	if ( msec < 0 || shot < length || start > shot - length ) {
		return qfalse;
	}
	VectorMA( muzzle, start, dir, from );
	VectorMA( from, length, dir, to );
	return qtrue;
}

qboolean CG_FleshStreak( const vec3_t muzzle, const vec3_t end, float length, float where,
		vec3_t from, vec3_t to ) {
	vec3_t	dir;
	float	shot, start;

	VectorSubtract( end, muzzle, dir );
	shot = VectorNormalize( dir );
	if ( shot < 100 ) {
		return qfalse;
	}
	if ( length > shot ) {
		length = shot;
	}
	start = where * ( shot - length );
	VectorMA( muzzle, start, dir, from );
	VectorMA( from, length, dir, to );
	return qtrue;
}

qboolean CG_Whizby( const vec3_t muzzle, const vec3_t end, const vec3_t listener, vec3_t at ) {
	vec3_t	dir, ear, nearest;
	float	shot, along;

	VectorSubtract( end, muzzle, dir );
	shot = VectorNormalize( dir );
	VectorSubtract( listener, muzzle, ear );
	along = DotProduct( ear, dir );
	if ( along < 64 || along + 64 > shot ) {
		return qfalse;
	}
	VectorMA( muzzle, along, dir, nearest );
	if ( Distance( nearest, listener ) > 140 ) {
		return qfalse;
	}
	VectorMA( nearest, -16, dir, at );
	return qtrue;
}
