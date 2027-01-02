// The machine gun a jeep's or tank's gunner works.  Include g_local.h first.
#ifndef G_VEHICLE_MG_H
#define G_VEHICLE_MG_H

#include "../qcommon/xpose.h"

#include "g_vehicle_def.h"

// a vehicle with no such gun is left without one
void		G_InitVehicleMG( gentity_t *vehicle, const vehicleDef_t *def );
// one server frame, with the gunner if there is one
void		G_VehicleMGThink( gentity_t *vehicle, gentity_t *gunner );
// the model's bones turned as the gun points
void		G_VehicleMGAim( const gentity_t *vehicle, xmBone_t *bones, int numBones );
// the script's fireGunner: the shot the think asked for
void		G_VehicleFireGunner( gentity_t *vehicle );
float		G_VehicleGunnerHeat( const gentity_t *vehicle );		// 0 cold .. 1
qboolean	G_VehicleGunnerOverheating( const gentity_t *vehicle );

#endif
