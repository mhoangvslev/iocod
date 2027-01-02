// The view and HUD of a player manning the Flak 88 (g_vehicle_gun.c)
#pragma once

// the gunner's mark, or the hint that the gun can be manned
void	CG_DrawVehicleGunHud( void );

// the model to draw for an entity: a vehicle's turned as its gun is aimed
qhandle_t CG_VehicleModel( const centity_t *cent, qhandle_t model );

qboolean	CG_OnVehicleGun( void );
// puts the camera at the gunner's eye, and then returns qtrue
qboolean	CG_VehicleGunView( void );
