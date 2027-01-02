#ifdef STANDALONE

#include "cg_local.h"
#include "cg_fx.h"
#include "../qcommon/bg_weapon_cod1.h"
#include "cg_vehicle_gun.h"
#include "cg_scrmsg.h"
#include "../qcommon/bg_turret.h"
#include "../qcommon/bg_vehicle_gun.h"
#include "../qcommon/bg_vehicle_seat.h"

// the player state says "on a gun" for a map's machine gun too, whose entity says so
static centity_t *VehicleGun( void ) {
	int			num = BG_TurretEntity( &cg.predictedPlayerState );
	centity_t	*cent = &cg_entities[num];

	return num && !BG_TurretSeat( &cg.predictedPlayerState ) && cent->currentValid
		&& !BG_IsTurret( &cent->currentState ) ? cent : NULL;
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

// a value of what the server says about a jeep's or tank's machine gun
static const char *CrewGunInfo( const entityState_t *es, const char *key ) {
	if ( es->eType != ET_GENERAL || es->time2 < 1 || es->time2 > MAX_TURRETS ) {
		return "";
	}
	return Info_ValueForKey( CG_ConfigString( CS_TURRETS + es->time2 - 1 ), key );
}

// the player in the gunner's seat, -1 for none
static int CrewGunner( int vehicle ) {
	int	i;

	if ( BG_TurretSeat( &cg.predictedPlayerState ) == SEAT_GUNNER
			&& BG_TurretEntity( &cg.predictedPlayerState ) == vehicle ) {
		return cg.predictedPlayerState.clientNum;
	}
	for ( i = 0; i < cg.snap->numEntities; i++ ) {
		const entityState_t	*es = &cg.snap->entities[i];

		if ( es->eType == ET_PLAYER && es->otherEntityNum == vehicle
				&& es->otherEntityNum2 == SEAT_GUNNER && es->number != cg.snap->ps.clientNum ) {
			return es->number;
		}
	}
	return -1;
}

// The machine gun follows its gunner's view, in the vehicle's space, and stays
// as it was left.  False if the vehicle has none or it was never turned.
static qboolean CrewGunAim( const centity_t *cent, vec3_t aim ) {
	static struct {
		int		modelindex;
		vec3_t	aim;
	} guns[MAX_GENTITIES];
	const entityState_t	*es = &cent->currentState;
	int					num = es->number;
	int					gunner, i;

	if ( !CrewGunInfo( es, "w" )[0] ) {
		return qfalse;
	}
	gunner = CrewGunner( num );
	if ( gunner >= 0 ) {
		vec3_t	axis[3], forward, local;

		AnglesToAxis( cent->lerpAngles, axis );
		AngleVectors( gunner == cg.predictedPlayerState.clientNum
			? cg.predictedPlayerState.viewangles : cg_entities[gunner].lerpAngles,
			forward, NULL, NULL );
		for ( i = 0; i < 3; i++ ) {
			local[i] = DotProduct( forward, axis[i] );
		}
		guns[num].modelindex = es->modelindex;
		vectoangles( local, guns[num].aim );
		guns[num].aim[PITCH] = Com_Clamp( -atof( CrewGunInfo( es, "u" ) ),
			atof( CrewGunInfo( es, "d" ) ), AngleNormalize180( guns[num].aim[PITCH] ) );
		guns[num].aim[ROLL] = 0;
	}
	if ( guns[num].modelindex != es->modelindex ) {
		return qfalse;
	}
	VectorCopy( guns[num].aim, aim );
	return qtrue;
}

qhandle_t CG_VehicleModel( const centity_t *cent, qhandle_t model ) {
	static struct {
		int			modelindex;
		qhandle_t	handle;
	} aimed[MAX_GENTITIES];
	const entityState_t	*es = &cent->currentState;
	const char			*name = CG_ConfigString( CS_MODELS + es->modelindex );
	int					num = es->number;
	vec3_t				aim, gunAim;
	qboolean			crewGun;

	if ( !strstr( name, "?turret" ) ) {
		return model;
	}
	Aim( cent, aim );
	crewGun = CrewGunAim( cent, gunAim );
	if ( aimed[num].modelindex != es->modelindex ) {
		// one that was never aimed shares the model at rest
		if ( !aim[PITCH] && !aim[YAW] && !crewGun ) {
			return model;
		}
		aimed[num].modelindex = es->modelindex;
		aimed[num].handle = trap_R_RegisterModel( va( "%s%d", name, num ) );
	}
	trap_R_AimXModel( aimed[num].handle, 0, 0, aim, crewGun ? gunAim : NULL );
	return aimed[num].handle;
}

qboolean CG_VehicleGunner( const centity_t *cent, qhandle_t anims[GUNNER_CLIPS],
		float frames[GUNNER_CLIPS], float weights[GUNNER_CLIPS], float *bodyYaw ) {
	int		i, j;

	for ( i = 0; i < cg.snap->numEntities; i++ ) {
		const entityState_t	*es = &cg.snap->entities[i];
		vec3_t				aim;

		if ( es->eType != ET_GENERAL || BG_IsTurret( es )
				|| es->otherEntityNum != cent->currentState.number
				|| !strstr( CG_ConfigString( CS_MODELS + es->modelindex ), "?turret" ) ) {
			continue;
		}
		// behind the breech, facing along the barrel: one pose, firing or not
		for ( j = 0; j < GUNNER_CLIPS; j++ ) {
			anims[j] = trap_R_RegisterXAnim( "pb_standMG42gunner_aim_forward_level" );
			frames[j] = 0;
			weights[j] = j ? 0 : 1;
		}
		Aim( &cg_entities[es->number], aim );
		*bodyYaw = cg_entities[es->number].currentState.angles[YAW] + aim[YAW];
		return qtrue;
	}
	return qfalse;
}

// a shot of a jeep's or tank's machine gun: flash and sound at its muzzle
qboolean CG_VehicleGunFire( centity_t *cent ) {
	const entityState_t	*es = &cent->currentState;
	// kept: posing the model reads more of the same string's values
	char				weapon[MAX_QPATH];
	orientation_t		tag;
	qhandle_t			model;
	vec3_t				axis[3], flash, forward, local;
	int					gunner, i;

	Q_strncpyz( weapon, CrewGunInfo( es, "w" ), sizeof( weapon ) );
	if ( !weapon[0] ) {
		return qfalse;
	}
	model = CG_VehicleModel( cent, cgs.gameModels[es->modelindex] );
	if ( !trap_R_LerpTag( &tag, model, 0, 0, 1.0f, "tag_secondary_flash" ) ) {
		return qtrue;
	}
	AnglesToAxis( cent->lerpAngles, axis );
	VectorCopy( cent->lerpOrigin, flash );
	VectorClear( forward );
	VectorCopy( tag.axis[0], local );
	for ( i = 0; i < 3; i++ ) {
		VectorMA( flash, tag.origin[i], axis[i], flash );
		VectorMA( forward, local[i], axis[i], forward );
	}
	gunner = CrewGunner( es->number );
	CG_PlayFx( atoi( CrewGunInfo( es, gunner == cg.predictedPlayerState.clientNum ? "v" : "o" ) ),
		flash, forward );
	if ( gunner >= 0 ) {
		trap_S_PlayWeapon( weapon, WEAPON_ACT_FIRE, flash, gunner );
	}
	return qtrue;
}

// the camera of one sitting in a jeep or tank: on its tags, and level
qboolean CG_VehicleSeatView( void ) {
	int				num = BG_TurretEntity( &cg.predictedPlayerState );
	int				seat = BG_TurretSeat( &cg.predictedPlayerState );
	centity_t		*cent = &cg_entities[num];
	orientation_t	tag, passenger;
	qhandle_t		model;
	vec3_t			offset, axis[3];
	const char		*name;
	int				i;

	if ( !num || !seat || !cent->currentValid || cg.renderingThirdPerson ) {
		return qfalse;
	}
	model = CG_VehicleModel( cent, cgs.gameModels[cent->currentState.modelindex] );
	name = BG_VehicleSeatEye( seat,
		!trap_R_LerpTag( &passenger, model, 0, 0, 1.0f, "tag_passenger" ), offset );
	if ( !trap_R_LerpTag( &tag, model, 0, 0, 1.0f, name ) ) {
		return qfalse;
	}
	VectorAdd( tag.origin, offset, offset );
	AnglesToAxis( cent->lerpAngles, axis );
	VectorCopy( cent->lerpOrigin, cg.refdef.vieworg );
	for ( i = 0; i < 3; i++ ) {
		VectorMA( cg.refdef.vieworg, offset[i], axis[i], cg.refdef.vieworg );
	}
	return qtrue;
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

// turned about its centre, in the HUD's 640 by 480
static void CG_DrawTurnedPic( float x, float y, float w, float h, float angle, const char *name ) {
	CG_AdjustFrom640( &x, &y, &w, &h );
	trap_R_DrawRotatePic2( x, y, w, h, 0, 0, 1, 1, angle, trap_R_RegisterShaderNoMip( name ) );
}

// the vehicle's outline with a dot at your seat, turning as you look around
static void CG_DrawSeatDiagram( int seat ) {
	centity_t		*cent = &cg_entities[BG_TurretEntity( &cg.predictedPlayerState )];
	orientation_t	passenger;
	qboolean		tank;
	float			turn;

	if ( !cent->currentValid ) {
		return;
	}
	tank = !trap_R_LerpTag( &passenger, cgs.gameModels[cent->currentState.modelindex],
		0, 0, 1.0f, "tag_passenger" );
	// the vehicle's front points where it is on screen; where the stock game draws it
	turn = AngleSubtract( cg.refdefViewAngles[YAW], cent->lerpAngles[YAW] );
	CG_DrawTurnedPic( 100, 434.375f, 40, 40, turn,
		tank ? "gfx/hud/hud@tankbody" : "gfx/hud/hud@jeepbody" );
	if ( tank ) {
		// the turret does not turn yet, so it lies along the hull
		CG_DrawTurnedPic( 100, 434.375f, 40, 40, turn, "gfx/hud/hud@tankbarrel" );
	}
	CG_DrawTurnedPic( 100, 434.375f, 40, 40, turn, BG_VehicleSeatIcon( seat, tank ) );
}

void CG_DrawVehicleGunHud( void ) {
	char	text[MAX_STRING_CHARS];
	vec4_t	dark = { 0, 0, 0, 0.6f };
	float	mark[2][4];
	int		i;
	float	icon[4];

	if ( BG_TurretSeat( &cg.predictedPlayerState ) ) {
		CG_DrawSeatDiagram( BG_TurretSeat( &cg.predictedPlayerState ) );
		if ( BG_TurretSeat( &cg.predictedPlayerState ) == SEAT_GUNNER && !cg.renderingThirdPerson ) {
			BG_VehicleMGMark( mark );
			for ( i = 0; i < 2; i++ ) {
				CG_FillRect( mark[i][0], mark[i][1], mark[i][2], mark[i][3], dark );
			}
		}
		return;
	}
	if ( CG_OnVehicleGun() ) {
		// it belongs to the gunner's own view
		if ( !cg.renderingThirdPerson ) {
			BG_VehicleGunMark( mark );
			for ( i = 0; i < 2; i++ ) {
				CG_FillRect( mark[i][0], mark[i][1], mark[i][2], mark[i][3], dark );
			}
		}
		return;
	}
	if ( !BG_TurretHinted( &cg.predictedPlayerState ) ) {
		return;
	}
	// the string names the key itself
	CG_FormatScriptMessage( BG_VehicleHintString(
		BG_TurretHintKind( &cg.predictedPlayerState ) ), text, sizeof( text ) );
	CG_DrawSmallStringColor( 320 - CG_DrawStrlen( text ) * SMALLCHAR_WIDTH * 0.5f, 300, text,
		colorWhite );
	BG_VehicleGunHintIcon( icon );
	CG_DrawPic( icon[0], icon[1], icon[2], icon[3], trap_R_RegisterShaderNoMip( "hintActivate" ) );
}

#endif
