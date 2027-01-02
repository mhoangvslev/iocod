// Where a map gun's bullets are seen to hit
#pragma once

#include "../qcommon/q_shared.h"

struct gentity_s;

// Draws the impact of one shot along angles from the gun's muzzle flash. The
// damage is done by another bullet, which starts higher (g_weapon_cod1.c).
// Leaves where the line ends in end, for the tracer; true if that is on a player.
qboolean G_TurretImpact( struct gentity_s *gunner, const char *weaponClass, const vec3_t flash,
	const vec3_t angles, vec3_t end );
