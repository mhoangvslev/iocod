// The view and HUD of a player manning the Flak 88 (g_vehicle_gun.c)
#pragma once

#include "../qcommon/bg_turret.h"
#include "../qcommon/bg_gunner.h"

// the gunner's mark, or the hint that the gun can be manned
void	CG_DrawVehicleGunHud( void );

// the model to draw for an entity: a vehicle's turned as its gun is aimed
qhandle_t CG_VehicleModel( const centity_t *cent, qhandle_t model );
// an EV_FIRE_WEAPON of a jeep or tank; false for anything else
qboolean	CG_VehicleGunFire( centity_t *cent );

// how the body of a player manning one is posed, as CG_TurretGunner does
qboolean	CG_VehicleGunner( const centity_t *cent, qhandle_t anims[GUNNER_CLIPS],
				float frames[GUNNER_CLIPS], float weights[GUNNER_CLIPS], float *bodyYaw );
// the camera of a player in a jeep or tank; false when in none
qboolean	CG_VehicleSeatView( void );
qboolean	CG_OnVehicleGun( void );
// puts the camera at the gunner's eye, and then returns qtrue
qboolean	CG_VehicleGunView( void );
