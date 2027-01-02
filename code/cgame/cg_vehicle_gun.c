#ifdef STANDALONE

#include "cg_local.h"
#include "cg_vehicle_gun.h"
#include "../qcommon/bg_turret.h"
#include "../qcommon/bg_vehicle_gun.h"

// the player state says "on a gun" for a map's machine gun too, whose entity says so
static centity_t *VehicleGun( void ) {
	int			num = BG_TurretEntity( &cg.predictedPlayerState );
	centity_t	*cent = &cg_entities[num];

	return num && cent->currentValid && !BG_IsTurret( &cent->currentState ) ? cent : NULL;
}

qboolean CG_OnVehicleGun( void ) {
	return VehicleGun() != NULL;
}

qboolean CG_VehicleGunView( void ) {
	centity_t	*cent = VehicleGun();

	if ( !cent || cg.renderingThirdPerson ) {
		return qfalse;
	}
	BG_VehicleGunEye( cent->lerpOrigin, cent->currentState.angles[YAW], cg.refdef.vieworg );
	return qtrue;
}

#endif
