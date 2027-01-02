/*
===========================================================================
cg_turret.c  --  machine guns fixed to a map (misc_mg42)

The game runs them (g_turret.c) and says in CS_TURRETS what each one is.
===========================================================================
*/
#ifdef STANDALONE

#include "cg_local.h"
#include "cg_fx.h"
#include "cg_scrmsg.h"
#include "cg_turret.h"
#include "../qcommon/bg_weapon_cod1.h"
#include "../qcommon/bg_turret.h"
#include "../game/bg_playeranim.h"

static struct {
	char		model[MAX_QPATH];
	qhandle_t	handle;
} models[MAX_TURRETS];

static const char *TurretInfo( const entityState_t *es, const char *key ) {
	if ( es->generic1 < 1 || es->generic1 > MAX_TURRETS ) {
		return "";
	}
	return Info_ValueForKey( CG_ConfigString( CS_TURRETS + es->generic1 - 1 ), key );
}

static qboolean OnThisGun( const centity_t *cent ) {
	return BG_TurretEntity( &cg.predictedPlayerState ) == cent->currentState.number;
}

// the gun's pitch and yaw from the way it was placed
static void Aim( const centity_t *cent, vec3_t aim ) {
	const entityState_t	*es = &cent->currentState;
	int					i;

	// your own follows your view, without waiting for the server
	if ( OnThisGun( cent ) ) {
		aim[PITCH] = AngleNormalize180( cg.predictedPlayerState.viewangles[PITCH] );
		aim[YAW] = AngleSubtract( cg.predictedPlayerState.viewangles[YAW], es->angles[YAW] );
	} else {
		for ( i = PITCH; i <= YAW; i++ ) {
			aim[i] = cent->interpolate ?
				LerpAngle( es->angles2[i], cent->nextState.angles2[i], cg.frameInterpolation ) :
				es->angles2[i];
		}
	}
	aim[ROLL] = 0;
}

// The gun's own clip: its fire one while it fires, else its idle one.  The
// stock game shows your own gun in first person idle even then.
static qhandle_t Clip( const centity_t *cent, float *frame ) {
	const entityState_t	*es = &cent->currentState;
	qboolean			fire = ( es->eFlags & EF_FIRING )
		&& !( OnThisGun( cent ) && !cg.renderingThirdPerson );
	const char			*name = TurretInfo( es, fire ? "f" : "i" );
	qhandle_t			anim = name[0] ? trap_R_RegisterXAnim( name ) : 0;

	*frame = anim ? BG_PlayerAnimFrame( cg.time, 0, qtrue, trap_R_XAnimNumFrames( anim ),
		trap_R_XAnimFramerate( anim ) ) : 0;
	return anim;
}

// the gun's model, posed as it is aimed now; each gun has its own copy
static qhandle_t Pose( centity_t *cent ) {
	const entityState_t	*es = &cent->currentState;
	const char			*name = CG_ConfigString( CS_MODELS + es->modelindex );
	int					i = es->generic1 - 1;
	vec3_t				aim;
	qhandle_t			anim;
	float				frame;

	if ( i < 0 || i >= MAX_TURRETS || !es->modelindex ) {
		return 0;
	}
	if ( strcmp( models[i].model, name ) || !models[i].handle ) {
		Q_strncpyz( models[i].model, name, sizeof( models[i].model ) );
		models[i].handle = trap_R_RegisterModel( va( "%s?turret%d", name, i ) );
	}
	Aim( cent, aim );
	anim = Clip( cent, &frame );
	trap_R_AimXModel( models[i].handle, anim, frame, aim, NULL );
	return models[i].handle;
}

// a tag of the posed gun in the world; the gun's own place if it has none
static void TagOrigin( const centity_t *cent, qhandle_t model, const char *tag, vec3_t out ) {
	orientation_t	or;
	vec3_t			axis[3];
	int				i;

	VectorCopy( cent->lerpOrigin, out );
	if ( !model || !trap_R_LerpTag( &or, model, 0, 0, 1.0f, tag ) ) {
		return;
	}
	AnglesToAxis( cent->currentState.angles, axis );
	for ( i = 0; i < 3; i++ ) {
		VectorMA( out, or.origin[i], axis[i], out );
	}
}

void CG_Turret( centity_t *cent ) {
	refEntity_t	ent;

	memset( &ent, 0, sizeof( ent ) );
	ent.hModel = Pose( cent );
	if ( !ent.hModel ) {
		return;
	}
	VectorCopy( cent->lerpOrigin, ent.origin );
	VectorCopy( cent->lerpOrigin, ent.oldorigin );
	AnglesToAxis( cent->currentState.angles, ent.axis );
	trap_R_AddRefEntityToScene( &ent );
}

static qboolean ClipDelta( const char *name, vec3_t offset, float *yaw ) {
	return trap_R_XAnimDelta( trap_R_RegisterXAnim( name ), offset, yaw );
}

qboolean CG_TurretGunner( const centity_t *cent, qhandle_t anims[GUNNER_CLIPS],
		float frames[GUNNER_CLIPS], float weights[GUNNER_CLIPS], float *bodyYaw ) {
	const entityState_t	*es;
	centity_t			*gun = NULL;
	gunnerPose_t		pose;
	vec3_t				tag, aim;
	int					i;

	for ( i = 0; i < cg.snap->numEntities && !gun; i++ ) {
		es = &cg.snap->entities[i];
		if ( BG_IsTurret( es ) && es->otherEntityNum == cent->currentState.number ) {
			gun = &cg_entities[es->number];
		}
	}
	if ( !gun ) {
		return qfalse;
	}
	es = &gun->currentState;
	TagOrigin( gun, Pose( gun ), "tag_weapon", tag );
	Aim( gun, aim );
	if ( !BG_GunnerPose( cent->currentState.eFlags & EF_PRONE ? TURRET_PRONE : TURRET_STAND,
			( es->eFlags & EF_FIRING ) != 0, aim[YAW], cent->lerpOrigin[2] - tag[2],
			ClipDelta, &pose ) ) {
		return qfalse;
	}
	for ( i = 0; i < GUNNER_CLIPS; i++ ) {
		anims[i] = trap_R_RegisterXAnim( pose.name[i] );
		// the fire clips loop; the aim ones are a single pose
		frames[i] = BG_PlayerAnimFrame( cg.time, 0, qtrue, trap_R_XAnimNumFrames( anims[i] ),
			trap_R_XAnimFramerate( anims[i] ) );
		weights[i] = pose.weight[i];
	}
	*bodyYaw = es->angles[YAW] + aim[YAW] + pose.yaw;
	return qtrue;
}

// the stock game shakes the view along the gun by this much while it fires
#define SHAKE_UNITS		0.5f
#define SHAKE_MSEC		100

qboolean CG_TurretView( void ) {
	int			num = BG_TurretEntity( &cg.predictedPlayerState );
	centity_t	*cent;
	vec3_t		forward;

	if ( !num ) {
		return qfalse;
	}
	cent = &cg_entities[num];
	if ( !cent->currentValid || !BG_IsTurret( &cent->currentState ) ) {
		return qfalse;
	}
	TagOrigin( cent, Pose( cent ), "tag_player", cg.refdef.vieworg );
	if ( cent->currentState.eFlags & EF_FIRING ) {
		float	phase = ( cg.time % SHAKE_MSEC ) / (float)SHAKE_MSEC;

		AngleVectors( cg.refdefViewAngles, forward, NULL, NULL );
		VectorMA( cg.refdef.vieworg, -SHAKE_UNITS * ( 1 - fabs( 2 * phase - 1 ) ), forward,
			cg.refdef.vieworg );
	}
	return qtrue;
}

qboolean CG_OnTurret( int clientNum ) {
	int i;

	if ( clientNum == cg.predictedPlayerState.clientNum ) {
		return BG_TurretEntity( &cg.predictedPlayerState ) != 0;
	}
	for ( i = 0; i < cg.snap->numEntities; i++ ) {
		const entityState_t *es = &cg.snap->entities[i];

		if ( BG_IsTurret( es ) && es->otherEntityNum == clientNum ) {
			return qtrue;
		}
	}
	return qfalse;
}

void CG_TurretFire( centity_t *cent ) {
	entityState_t	*es = &cent->currentState;
	vec3_t			flash, aim, angles, forward;

	TagOrigin( cent, Pose( cent ), "tag_flash", flash );
	Aim( cent, aim );
	VectorSet( angles, aim[PITCH], es->angles[YAW] + aim[YAW], 0 );
	AngleVectors( angles, forward, NULL, NULL );
	// the world flash seen from right behind it would fill the screen
	CG_PlayFx( OnThisGun( cent ) ? es->modelindex2 : es->frame, flash, forward );
	// the client keeps one machine gun loop for each player: the gunner's
	if ( es->otherEntityNum >= 0 && es->otherEntityNum < MAX_CLIENTS ) {
		trap_S_PlayWeapon( TurretInfo( es, "w" ), WEAPON_ACT_FIRE, flash, es->otherEntityNum );
	}
}

// the gun the player could get on now, NULL for none
static centity_t *UsableTurret( void ) {
	playerState_t	*ps = &cg.predictedPlayerState;
	vec3_t			eye, forward, aimPoint;
	int				i;

	if ( ps->pm_type != PM_NORMAL || ps->stats[STAT_HEALTH] <= 0 ) {
		return NULL;
	}
	VectorCopy( ps->origin, eye );
	eye[2] += ps->viewheight;
	AngleVectors( ps->viewangles, forward, NULL, NULL );
	for ( i = 0; i < cg.snap->numEntities; i++ ) {
		centity_t		*cent = &cg_entities[cg.snap->entities[i].number];
		entityState_t	*es = &cent->currentState;
		turretArcs_t	arcs;

		if ( !BG_IsTurret( es ) || es->otherEntityNum != ENTITYNUM_NONE
				|| Distance( eye, cent->lerpOrigin ) > TURRET_USE_RANGE * 2 ) {
			continue;
		}
		if ( sscanf( TurretInfo( es, "a" ), "%f %f %f %f", &arcs.left, &arcs.right,
				&arcs.top, &arcs.bottom ) != 4 ) {
			continue;
		}
		TagOrigin( cent, Pose( cent ), "tag_aim", aimPoint );
		if ( BG_TurretCanUse( eye, forward, ps->origin, ps->groundEntityNum != ENTITYNUM_NONE,
				cent->lerpOrigin, aimPoint, es->angles[YAW], &arcs ) ) {
			return cent;
		}
	}
	return NULL;
}

static const char *UseKey( void ) {
	static char	name[16];
	int			key = trap_Key_GetKey( "+activate" );

	if ( key <= ' ' || key >= 127 ) {
		return "+activate";
	}
	Com_sprintf( name, sizeof( name ), "%c", toupper( key ) );
	return name;
}

void CG_DrawTurretHud( void ) {
	int			num = BG_TurretEntity( &cg.predictedPlayerState );
	centity_t	*cent;
	char		text[MAX_STRING_CHARS];

	if ( num ) {
		const entityState_t	*es = &cg_entities[num].currentState;
		float				size = atof( TurretInfo( es, "s" ) );
		const char			*shader = TurretInfo( es, "r" );

		if ( shader[0] && size > 0 ) {
			CG_DrawPic( 320 - size * 0.5f, 240 - size * 0.5f, size, size,
				trap_R_RegisterShaderNoMip( shader ) );
		}
		return;
	}
	cent = UsableTurret();
	if ( !cent || !TurretInfo( &cent->currentState, "h" )[0] ) {
		return;
	}
	// the string names the key with "%s"
	CG_FormatScriptMessage( va( "%s\x15%s", TurretInfo( &cent->currentState, "h" ), UseKey() ),
		text, sizeof( text ) );
	CG_DrawSmallStringColor( 320 - CG_DrawStrlen( text ) * SMALLCHAR_WIDTH * 0.5f, 300, text,
		colorWhite );
}

#endif
