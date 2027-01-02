// Which camera a player has on a map gun
#pragma once

#include "../qcommon/q_shared.h"

typedef struct {
	qboolean	gunView;	// the gun's view is the whole view
	float		lift;		// from where the camera starts up to the third person's focus
} gunCamera_t;

// onGun: the camera is already at the gun's tag_player
void CG_GunCamera( qboolean onGun, qboolean thirdPerson, int viewheight, gunCamera_t *out );
