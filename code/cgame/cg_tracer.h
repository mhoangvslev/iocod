// Where a bullet's tracer is drawn and where its passing is heard, as retail
// does. See docs/weapons-and-damage.md.
#ifndef CG_TRACER_H
#define CG_TRACER_H

#include "../qcommon/q_shared.h"

// The streak msec after the shot, flying from muzzle to a length short of end.
// qfalse once it is over, and always for a shot shorter than the streak.
qboolean CG_TracerSegment( const vec3_t muzzle, const vec3_t end, float length, float speed,
	int msec, vec3_t from, vec3_t to );

// The still streak of a flesh hit, at where (0 to 1) along the shot
qboolean CG_FleshStreak( const vec3_t muzzle, const vec3_t end, float length, float where,
	vec3_t from, vec3_t to );

// Whether a bullet passes the listener closely enough to be heard, and where
qboolean CG_Whizby( const vec3_t muzzle, const vec3_t end, const vec3_t listener, vec3_t at );

#endif
