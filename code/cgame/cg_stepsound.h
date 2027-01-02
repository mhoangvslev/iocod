// Footstep and landing sound aliases by surface type. See docs/sound.md.
#ifndef CG_STEPSOUND_H
#define CG_STEPSOUND_H

#include "../qcommon/q_shared.h"

// "<kind>_<surface>" for the surface type in a CoD surfaceFlags value,
// such as "step_run_snow". kind is "step_run" or "land".
void CG_StepAlias( char *out, int size, const char *kind, int surfaceFlags );

// The box swept to find what the player at origin stands on
void CG_GroundProbe( const vec3_t origin, vec3_t mins, vec3_t maxs, vec3_t end );

// "grenade_explode_default" or "rocket_explode_default" for the weapon of a
// missile event, qfalse for other weapons
qboolean CG_BlastAlias( char *out, int size, int weapon, int ownSound );

// The aliases a movement event plays, NULL where there is none
typedef struct {
	const char	*surface;	// a kind for CG_StepAlias, off with cg_footsteps
	const char	*gear;		// the rattle of the kit
	const char	*extra;
} cgMoveSound_t;

// qfalse for events that are not movement. sprinting is only known for the
// own player, eventParm of a landing is the damage taken.
qboolean CG_MoveSounds( cgMoveSound_t *out, int event, qboolean sprinting, int eventParm );

#endif
