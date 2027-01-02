// The machine guns fixed to a map: drawing them, and being on one
#ifndef CG_TURRET_H
#define CG_TURRET_H

#define TURRET_FOV	55.0f	// the stock game's, fixed while on a gun

void		CG_Turret( centity_t *cent );
// the camera of a player on a gun; false when on none
qboolean	CG_TurretView( void );
// a shot's flash and sound
void		CG_TurretFire( centity_t *cent );
// the gun's crosshair, or the hint that one can be used
void		CG_DrawTurretHud( void );

#endif
