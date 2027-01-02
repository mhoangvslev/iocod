// The machine guns fixed to a map: drawing them, and being on one
#ifndef CG_TURRET_H
#define CG_TURRET_H

#include "../qcommon/bg_turret.h"
#include "../qcommon/bg_gunner.h"

#define TURRET_FOV	55.0f	// the stock game's, fixed while on a gun

void		CG_Turret( centity_t *cent );
// the camera of a player on a gun; false when on none
qboolean	CG_TurretView( void );
// a shot's flash and sound
// whether this player is on a fixed gun
qboolean	CG_OnTurret( int clientNum );
void		CG_TurretFire( centity_t *cent );
// for a player on a gun: the clips their body mixes and the way it faces
qboolean	CG_TurretGunner( const centity_t *cent, qhandle_t anims[GUNNER_CLIPS],
				float frames[GUNNER_CLIPS], float weights[GUNNER_CLIPS], float *bodyYaw );
// the gun's crosshair, or the hint that one can be used
void		CG_DrawTurretHud( void );

#endif
