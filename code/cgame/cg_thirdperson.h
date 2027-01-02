// The third person camera of the retail game. See docs/client-and-hud.md.
#ifndef CG_THIRDPERSON_H
#define CG_THIRDPERSON_H

#include "../qcommon/q_shared.h"

// Where the camera wants to be for an eye looking along angles, before walls
// are allowed for, and the point it looks at. orbit swings it round the eye.
void CG_ThirdPersonCamera( const vec3_t eye, const vec3_t angles, float orbit, float range,
	vec3_t focus, vec3_t view );

#endif
