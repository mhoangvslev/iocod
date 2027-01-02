// Footstep and landing sound aliases by surface type. See docs/sound.md.
#ifndef CG_STEPSOUND_H
#define CG_STEPSOUND_H

#include "../qcommon/q_shared.h"

// "<kind>_<surface>" for the surface type in a CoD surfaceFlags value,
// such as "step_run_snow". kind is "step_run" or "land".
void CG_StepAlias( char *out, int size, const char *kind, int surfaceFlags );

// "prone", "walk", "sprint" or "run": the end of "step_<kind>_<surface>"
const char *CG_StepKind( qboolean prone, qboolean walking, qboolean sprinting );

// The box swept to find what the player at origin stands on
void CG_GroundProbe( const vec3_t origin, vec3_t mins, vec3_t maxs, vec3_t end );

// "grenade_explode_default" or "rocket_explode_default" for the weapon of a
// missile event, qfalse for other weapons
qboolean CG_BlastAlias( char *out, int size, int weapon, int ownSound );

#endif
