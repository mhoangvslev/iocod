#ifdef STANDALONE

#include "cg_local.h"
#include "cg_vehicle_gun.h"
#include "cg_scrmsg.h"
#include "../qcommon/bg_turret.h"
#include "../qcommon/bg_vehicle_gun.h"

// the player state says "on a gun" for a map's machine gun too, whose entity says so
static centity_t *VehicleGun( void ) {
	int			num = BG_TurretEntity( &cg.predictedPlayerState );
	centity_t	*cent = &cg_entities[num];

	return num && cent->currentValid && !BG_IsTurret( &cent->currentState ) ? cent : NULL;
}

// the aim the server gives it, smoothed between snapshots
static void Aim( const centity_t *cent, vec3_t aim ) {
	const entityState_t	*es = &cent->currentState;
	int					i;

	for ( i = PITCH; i <= YAW; i++ ) {
		aim[i] = cent->interpolate ?
			LerpAngle( es->angles2[i], cent->nextState.angles2[i], cg.frameInterpolation ) :
			es->angles2[i];
	}
	aim[ROLL] = 0;
}

qhandle_t CG_VehicleModel( const centity_t *cent, qhandle_t model ) {
	static struct {
		int			modelindex;
		qhandle_t	handle;
	} aimed[MAX_GENTITIES];
	const entityState_t	*es = &cent->currentState;
	const char			*name = CG_ConfigString( CS_MODELS + es->modelindex );
	int					num = es->number;
	vec3_t				aim;

	if ( !strstr( name, "?turret" ) ) {
		return model;
	}
	Aim( cent, aim );
	if ( aimed[num].modelindex != es->modelindex ) {
		// one that was never aimed shares the model at rest
		if ( !aim[PITCH] && !aim[YAW] ) {
			return model;
		}
		aimed[num].modelindex = es->modelindex;
		aimed[num].handle = trap_R_RegisterModel( va( "%s%d", name, num ) );
	}
	trap_R_AimXModel( aimed[num].handle, aim );
	return aimed[num].handle;
}

qboolean CG_OnVehicleGun( void ) {
	return VehicleGun() != NULL;
}

qboolean CG_VehicleGunView( void ) {
	centity_t	*cent = VehicleGun();

	vec3_t		aim;

	if ( !cent || cg.renderingThirdPerson ) {
		return qfalse;
	}
	Aim( cent, aim );
	BG_VehicleGunEye( cent->lerpOrigin, cent->currentState.angles[YAW] + aim[YAW],
		cg.refdef.vieworg );
	return qtrue;
}

// the only such gun in the game
#define HINT_STRING		"GMI_VEHICLE_FLAK88_HINT"

void CG_DrawVehicleGunHud( void ) {
	char	text[MAX_STRING_CHARS];
	vec4_t	dark = { 0, 0, 0, 0.6f };
	float	mark[2][4];
	int		i;
	float	icon[4];

	if ( CG_OnVehicleGun() ) {
		BG_VehicleGunMark( mark );
		for ( i = 0; i < 2; i++ ) {
			CG_FillRect( mark[i][0], mark[i][1], mark[i][2], mark[i][3], dark );
		}
		return;
	}
	if ( !BG_TurretHinted( &cg.predictedPlayerState ) ) {
		return;
	}
	// the string names the key itself
	CG_FormatScriptMessage( HINT_STRING, text, sizeof( text ) );
	CG_DrawSmallStringColor( 320 - CG_DrawStrlen( text ) * SMALLCHAR_WIDTH * 0.5f, 300, text,
		colorWhite );
	BG_VehicleGunHintIcon( icon );
	CG_DrawPic( icon[0], icon[1], icon[2], icon[3], trap_R_RegisterShaderNoMip( "hintActivate" ) );
}

#endif
