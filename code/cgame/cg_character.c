// Draws another player from the models the server's character script gave them
// (CS_CHARACTERS): the body, posed as mp/playeranim.script says for what the
// player is doing, and the head, gear and weapon skinned on that pose.
#include "cg_local.h"
#include "cg_turret.h"
#include "cg_vehicle_gun.h"
#include "cg_ownbody.h"
#include "../qcommon/bg_turret.h"
#include "../qcommon/bg_vehicle_seat.h"

#ifdef STANDALONE

#include "../game/bg_character.h"
#include "../game/bg_playeranim.h"
#include "cg_fxsim.h"
#include "cg_fx.h"
#include "../qcommon/bg_weapon_cod1.h"

#define	ANIM_SCRIPT_SIZE	65536

typedef struct {
	character_t	character;
	qhandle_t	models[CHARACTER_MAX_PARTS];
} cgModels_t;

// a death: which animation, since when, and who died holding what
typedef struct {
	qboolean			valid;
	int					clientNum;
	int					time;			// the server's time of death
	playerAnimChoice_t	choice;
	cgModels_t			body;
} cgDeath_t;

// a player as last seen alive
typedef struct {
	char				text[MAX_INFO_STRING];	// CS_CHARACTERS as last read
	cgModels_t			live;
	playerAnimTrack_t	track;
	int					action, actionTime;	// from this frame's events
	int					firedTime;			// of the last shot
	float				drawnYaw;			// the way the body was last drawn
} cgPlayer_t;

static cgPlayer_t			players[MAX_CLIENTS];
static cgDeath_t			bodies[MAX_GENTITIES];		// what each dead entity shows
static playerAnimScript_t	animScript;
static qboolean				animScriptRead;

static void CG_ReadAnimScript( void ) {
	static char		text[ANIM_SCRIPT_SIZE];
	fileHandle_t	f;
	int				len;

	animScriptRead = qtrue;
	len = trap_FS_FOpenFile( "mp/playeranim.script", &f, FS_READ );
	if ( !f ) {
		CG_Printf( "WARNING: no mp/playeranim.script, players stand still\n" );
		return;
	}
	if ( len >= (int)sizeof( text ) ) {
		CG_Printf( "WARNING: mp/playeranim.script is too long\n" );
		len = sizeof( text ) - 1;
	}
	trap_FS_Read( text, len, f );
	text[len] = '\0';
	trap_FS_FCloseFile( f );
	BG_ParsePlayerAnimScript( &animScript, text );
}

// The pose is held in the model, so every player and body has its own copies
static void CG_RegisterCharacter( cgModels_t *m, int instance ) {
	int i;

	for ( i = 0; i < m->character.numParts; i++ ) {
		m->models[i] = trap_R_RegisterModel( va( "%s?%i",
			CG_ConfigString( CS_MODELS + m->character.parts[i].model ), instance ) );
	}
}

static cgPlayer_t *CG_CharacterForClient( int clientNum ) {
	cgPlayer_t	*p = &players[clientNum];
	const char	*text = CG_ConfigString( CS_CHARACTERS + clientNum );

	// a new map or renderer forgets the handles; cg_t is cleared with them
	if ( !cg.charactersLoaded[clientNum] ) {
		memset( p, 0, sizeof( *p ) );
	} else if ( !strcmp( p->text, text ) ) {
		return p;
	}
	cg.charactersLoaded[clientNum] = qtrue;
	Q_strncpyz( p->text, text, sizeof( p->text ) );
	BG_CharacterDecode( p->text, &p->live.character );
	CG_RegisterCharacter( &p->live, clientNum );
	return p;
}

// movement, strafing and aiming as the entity shows them
// The sound of what another player does with the weapon in their hand.  Our own
// weapon is run by the client, so its events are only marked as dealt with.
qboolean CG_PlayOtherWeaponSound( const centity_t *cent, int act ) {
	const entityState_t	*es = &cent->currentState;
	const cgPlayer_t	*p;

	if ( es->number >= MAX_CLIENTS ) {
		return qfalse;
	}
	if ( es->number == cg.snap->ps.clientNum ) {
		return qtrue;
	}
	p = CG_CharacterForClient( es->number );
	// without a weapon there is nothing to play, but a reload sound may need stopping
	trap_S_PlayWeapon( p->live.character.weapon, act, cent->lerpOrigin, es->number );
	return p->live.character.weapon[0] != 0;
}

static void CG_ReadMovement( const centity_t *cent, const cgModels_t *m, playerAnimState_t *state ) {
	const entityState_t	*es = &cent->currentState;
	vec3_t				angles, forward, right;

	VectorClear( angles );
	angles[YAW] = cent->lerpAngles[YAW];
	AngleVectors( angles, forward, right, NULL );
	BG_PlayerAnimMovement( es->eFlags, DotProduct( es->pos.trDelta, forward ),
		DotProduct( es->pos.trDelta, right ), state );
	state->weapon = m->character.weapon;
	state->weaponClass = m->character.weaponClass;
}

// what the entity shows a player doing
static void CG_AnimInput( const centity_t *cent, const cgModels_t *m, playerAnimInput_t *in ) {
	const entityState_t *es = &cent->currentState;

	in->eFlags = es->eFlags;
	VectorCopy( es->pos.trDelta, in->velocity );
	in->yaw = cent->lerpAngles[YAW];
	in->onGround = es->groundEntityNum != ENTITYNUM_NONE;
	in->weapon = m->character.weapon;
	in->weaponClass = m->character.weaponClass;
}

// The death this dead player or body shows.  The server puts the time of death
// in time2, so the player and the body made of them share it, and a body first
// seen long after lies still: its animation is over.
static cgDeath_t *CG_DeathFor( const centity_t *cent ) {
	const entityState_t	*es = &cent->currentState;
	cgDeath_t			*body = &bodies[es->number];
	cgPlayer_t			*p;
	playerAnimState_t	state;
	int					death = ( es->legsAnim & ~ANIM_TOGGLEBIT ) / 2;

	if ( !body->valid || body->clientNum != es->clientNum || body->time != es->time2 ) {
		p = CG_CharacterForClient( es->clientNum );
		memset( body, 0, sizeof( *body ) );
		body->valid = qtrue;
		body->clientNum = es->clientNum;
		body->time = es->time2;
		body->body.character = p->live.character;
		if ( BG_PlayerAnimSawDeath( &p->track, es->time2 ) ) {
			// how they were moving before the shot pushed them
			state = p->track.state;
		} else {
			playerAnimTrack_t	now;
			playerAnimInput_t	in;

			memset( &now, 0, sizeof( now ) );
			CG_AnimInput( cent, &body->body, &in );
			BG_PlayerAnimTrack( &animScript, &now, &in, cg.time );
			state = now.state;
		}
		state.weapon = body->body.character.weapon;
		state.weaponClass = body->body.character.weaponClass;
		BG_PlayerAnimDeath( &animScript, &state, death, es->clientNum, &body->choice );
	}
	// its own models: the player may be back and drawn alive meanwhile
	CG_RegisterCharacter( &body->body, MAX_CLIENTS + es->number );
	return body;
}

// a body in this snapshot that shows this player's death
static qboolean CG_HasBody( const entityState_t *player ) {
	int i;

	for ( i = 0; i < cg.snap->numEntities; i++ ) {
		const entityState_t *es = &cg.snap->entities[i];

		if ( es->eType == ET_PLAYER && es->number >= MAX_CLIENTS
			&& es->clientNum == player->clientNum && ( es->eFlags & EF_DEAD )
			&& es->time2 == player->time2 ) {
			return qtrue;
		}
	}
	return qfalse;
}

// an animation's length in msec
static int CG_AnimTime( const char *name ) {
	qhandle_t	anim = trap_R_RegisterXAnim( name );

	return BG_PlayerAnimLength( trap_R_XAnimNumFrames( anim ), trap_R_XAnimFramerate( anim ) );
}

// the speed an animation was made for, from how far it travels
static float CG_MoveSpeed( const char *name ) {
	qhandle_t	anim = trap_R_RegisterXAnim( name );

	return BG_PlayerAnimSpeed( trap_R_XAnimDistance( anim ), trap_R_XAnimNumFrames( anim ),
		trap_R_XAnimFramerate( anim ) );
}

// an animation and its frame, msec into it; looping or held on the last frame
static qhandle_t CG_AnimFrame( const char *name, int at, qboolean loop, float *frame ) {
	qhandle_t	anim = trap_R_RegisterXAnim( name );

	*frame = BG_PlayerAnimFrame( at, 0, loop, trap_R_XAnimNumFrames( anim ),
		trap_R_XAnimFramerate( anim ) );
	return anim;
}

// a part of the pose, with what it is crossfading from
static void CG_PosePart( const char *name, int start, qboolean loop, const char *from,
		int fromAt, qboolean fromLoop, float blend, xmPosePart_t *part ) {
	memset( part, 0, sizeof( *part ) );
	part->anim = CG_AnimFrame( name, cg.time - start, loop, &part->frame );
	part->blend = blend;
	if ( blend < 1.0f && from ) {
		// held where it had got to
		part->from = CG_AnimFrame( from, fromAt, fromLoop, &part->fromFrame );
	}
}

// what the held weapon shows others when it fires, read once per weapon
typedef struct {
	char	weapon[CHARACTER_MAX_TAG];
	char	flash[MAX_QPATH], shell[MAX_QPATH];
} cgFireEffects_t;

static const cgFireEffects_t *CG_FireEffects( const char *weapon ) {
	static cgFireEffects_t	cache[64];
	static int				count;
	static weaponDef_t		def;
	cgFireEffects_t			*fire;
	int						i;

	for ( i = 0; i < count; i++ ) {
		if ( !Q_stricmp( cache[i].weapon, weapon ) ) {
			return &cache[i];
		}
	}
	if ( count == ARRAY_LEN( cache ) || !BG_ParseWeaponDef( weapon, &def ) ) {
		return NULL;
	}
	fire = &cache[count++];
	Q_strncpyz( fire->weapon, weapon, sizeof( fire->weapon ) );
	Q_strncpyz( fire->flash, def.worldFlashEffect, sizeof( fire->flash ) );
	Q_strncpyz( fire->shell, def.shellEjectEffect, sizeof( fire->shell ) );
	return fire;
}

// plays an effect at a bone of the weapon model, just posed on the body which stands at ent
static void CG_PlayAtBone( const char *effect, qhandle_t gun, const refEntity_t *ent, const char *bone ) {
	orientation_t	tag;
	vec3_t			origin, axis[3], body[3];

	if ( !effect[0] || !trap_R_LerpTag( &tag, gun, 0, 0, 0, bone ) ) {
		return;
	}
	AxisCopy( (vec3_t *)ent->axis, body );
	FX_TagPlace( ent->origin, body, tag.origin, tag.axis, origin, axis );
	CG_PlayFxFile( effect, origin, axis );
}

static void CG_AddFireEffects( qhandle_t gun, const refEntity_t *ent, const char *weapon ) {
	const cgFireEffects_t	*fire = CG_FireEffects( weapon );

	if ( fire ) {
		CG_PlayAtBone( fire->flash, gun, ent, "tag_flash" );
		CG_PlayAtBone( fire->shell, gun, ent, "tag_brass" );
	}
}

// added to the parts of the body being drawn: your own, unseen, in first person
static int	bodyRenderfx;

// the body and what hangs on it, as last posed, facing yaw; armed: with the
// weapon in their hand; fired: it has just gone off
static void CG_AddPosed( const centity_t *cent, const cgModels_t *m, float yaw, qboolean armed,
		qboolean fired ) {
	refEntity_t	ent;
	vec3_t		angles;
	int			i;

	if ( cent->currentState.number < MAX_CLIENTS ) {
		players[cent->currentState.number].drawnYaw = yaw;
	}
	memset( &ent, 0, sizeof( ent ) );
	ent.reType = RT_MODEL;
	ent.renderfx = RF_LIGHTING_ORIGIN | bodyRenderfx;
	VectorCopy( cent->lerpOrigin, ent.origin );
	VectorCopy( cent->lerpOrigin, ent.oldorigin );
	VectorCopy( cent->lerpOrigin, ent.lightingOrigin );
	// the height stock lights a character at, by stance
	ent.lightingOrigin[2] += ( cent->currentState.eFlags & EF_PRONE ) ? 12
		: ( cent->currentState.eFlags & EF_CROUCHING ) ? 20 : 32;
	VectorClear( angles );
	angles[YAW] = yaw;
	AnglesToAxis( angles, ent.axis );

	for ( i = 0; i < m->character.numParts; i++ ) {
		if ( !m->models[i]
				|| ( !armed && !Q_stricmp( m->character.parts[i].tag, "tag_weapon_right" ) ) ) {
			continue;
		}
		if ( i ) {
			trap_R_AttachXModelPose( m->models[i], m->models[0], m->character.parts[i].tag );
		}
		ent.hModel = m->models[i];
		trap_R_AddRefEntityToScene( &ent );
		if ( fired && !Q_stricmp( m->character.parts[i].tag, "tag_weapon_right" ) ) {
			CG_AddFireEffects( m->models[i], &ent, m->character.weapon );
		}
	}
}

// yaw is the way the legs face; turn bends the bones from there to the aim
static void CG_AddCharacter( const centity_t *cent, const cgModels_t *m,
		const playerAnimPose_t *pose, float yaw, const playerAnimBones_t *turn, qboolean fired ) {
	xmPosePart_t	legs, torso;

	if ( !m->character.numParts || !m->models[0] ) {
		return;
	}
	CG_PosePart( pose->legs, pose->legsStart, pose->legsLoop, pose->fromLegs,
		pose->fromLegsTime, pose->fromLegsLoop, pose->legsBlend, &legs );
	CG_PosePart( pose->torso, pose->torsoStart, pose->torsoLoop, pose->fromTorso,
		pose->fromTorsoTime, pose->fromTorsoLoop, pose->torsoBlend, &torso );
	trap_R_UpdateXModelPose( m->models[0], &legs, &torso, turn );
	CG_AddPosed( cent, m, yaw, qtrue, fired );
}

// One in a jeep or tank is posed by the script's line for the seat, and stays
// with the vehicle rather than the view.  False on foot.
static qboolean CG_AddSeated( const centity_t *cent, const cgModels_t *m,
		const playerAnimTrack_t *track, const playerAnimInput_t *in ) {
	const entityState_t	*es = &cent->currentState;
	int					num, seat;
	centity_t			*vehicle;
	orientation_t		tag;
	playerAnimState_t	state;
	playerAnimChoice_t	choice;
	playerAnimTrack_t	sitting;
	playerAnimBones_t	turn;
	xmPosePart_t		legs, torso;
	const char			*legsName, *torsoName;
	qboolean			tank;
	float				yaw;

	if ( es->number == cg.snap->ps.clientNum ) {
		seat = BG_TurretSeat( &cg.predictedPlayerState );
		num = seat ? BG_TurretEntity( &cg.predictedPlayerState ) : 0;
	} else {
		seat = es->otherEntityNum2;
		num = es->otherEntityNum;
	}
	vehicle = &cg_entities[num];
	if ( !seat || !num || !vehicle->currentValid ) {
		return qfalse;
	}
	tank = !trap_R_LerpTag( &tag, cgs.gameModels[vehicle->currentState.modelindex],
		0, 0, 1.0f, "tag_passenger" );
	// a tank's driver is inside
	if ( ( tank && seat == SEAT_DRIVER ) || !m->character.numParts || !m->models[0] ) {
		return qtrue;
	}
	state = track->state;
	state.moveType = PAL_IDLE;
	BG_PlayerAnimSeat( seat, tank, &state );
	if ( !BG_PlayerAnimSelect( &animScript, PAL_IDLE, &state, 0, &choice ) ) {
		return qtrue;
	}
	legsName = choice.legs;
	torsoName = choice.torso ? choice.torso : choice.legs;
	// the script names a set of turning clips for the crew; the level one is played
	if ( seat != SEAT_PASSENGER ) {
		legsName = torsoName = tank ? "pb_standMG42gunner_aim_forward_level"
			: seat == SEAT_DRIVER ? "c_mp_jeep_driver_idle" : "c_mp_jeep_gunner_idle";
	} else if ( !legsName ) {
		return qtrue;
	}
	CG_PosePart( legsName, 0, qtrue, NULL, 0, qfalse, 1.0f, &legs );
	CG_PosePart( torsoName, 0, qtrue, NULL, 0, qfalse, 1.0f, &torso );

	// a gunner swings with the view; the others face the vehicle's front
	yaw = seat == SEAT_GUNNER ? cent->lerpAngles[YAW] : vehicle->lerpAngles[YAW];
	if ( seat == SEAT_PASSENGER ) {
		// the chest and head turn after the view
		sitting = *track;
		sitting.legsYaw = yaw;
		sitting.torsoYaw = cent->lerpAngles[YAW];
		BG_PlayerAnimBones( &sitting, in->eFlags, cent->lerpAngles[YAW],
			cent->lerpAngles[PITCH], &turn );
	}
	trap_R_UpdateXModelPose( m->models[0], &legs, &torso,
		seat == SEAT_PASSENGER ? &turn : NULL );
	// the crew's hands are on the controls
	CG_AddPosed( cent, m, yaw, seat == SEAT_PASSENGER, qfalse );
	return qtrue;
}

// a player on a fixed gun is posed by the gun, not by the script
static qboolean CG_AddGunner( const centity_t *cent, const cgModels_t *m ) {
	qhandle_t	anims[GUNNER_CLIPS];
	float		frames[GUNNER_CLIPS], weights[GUNNER_CLIPS], yaw;

	if ( !m->character.numParts || !m->models[0]
			|| ( !CG_TurretGunner( cent, anims, frames, weights, &yaw )
				&& !CG_VehicleGunner( cent, anims, frames, weights, &yaw ) ) ) {
		return qfalse;
	}
	trap_R_BlendPlayerPose( m->models[0], anims, frames, weights );
	// their hands are on the gun: the weapon they carry is not drawn
	CG_AddPosed( cent, m, yaw, qfalse, qfalse );
	return qtrue;
}

// Where the head of a living player's body is, in the model, as it was last
// drawn, and the way the model faced.  None for your own body in first person.
qboolean CG_CharacterHead( const centity_t *cent, vec3_t head, float *yaw ) {
	const entityState_t	*es = &cent->currentState;
	orientation_t		tag;

	if ( es->number >= MAX_CLIENTS
		|| !CG_BodyShown( es->number, cg.snap->ps.clientNum, cg.renderingThirdPerson )
		|| !players[es->number].live.models[0]
		|| !trap_R_LerpTag( &tag, players[es->number].live.models[0], 0, 0, 1.0f, "Bip01 Head" ) ) {
		return qfalse;
	}
	VectorCopy( tag.origin, head );
	*yaw = players[es->number].drawnYaw;
	return qtrue;
}

// An event about what another player does with their weapon.  Events are read
// before the entities are drawn, so the action is kept for the drawing.
void CG_PlayerWeaponEvent( const centity_t *cent, int event ) {
	const entityState_t	*es = &cent->currentState;
	cgPlayer_t			*p;

	// in first person your own body is not drawn
	if ( es->number >= MAX_CLIENTS || ( es->eFlags & EF_DEAD )
		|| !CG_BodyShown( es->number, cg.snap->ps.clientNum, cg.renderingThirdPerson ) ) {
		return;
	}
	p = CG_CharacterForClient( es->clientNum );
	p->action = BG_PlayerAnimEventAction( event );
	p->actionTime = cg.time;
	if ( event == EV_FIRE_WEAPON ) {
		p->firedTime = cg.time;
	}
}

static qboolean CG_RayTracing( void ) {
	char	value[8];

	trap_Cvar_VariableStringBuffer( "r_rayTracing", value, sizeof( value ) );
	return atoi( value ) != 0;
}

void CG_DrawCharacter( centity_t *cent ) {
	const entityState_t	*es = &cent->currentState;
	// your own body is seen only from outside, but how you move is watched in
	// first person too, for your death
	qboolean			own = es->number == cg.snap->ps.clientNum;
	playerAnimInput_t	in;
	playerAnimPose_t	pose;
	playerAnimBones_t	turn;
	cgPlayer_t			*p;

	bodyRenderfx = 0;
	if ( es->eFlags & EF_NODRAW ) {
		return;
	}
	if ( !animScriptRead ) {
		CG_ReadAnimScript();
	}

	if ( es->eFlags & EF_DEAD ) {
		cgDeath_t *body;

		if ( own ) {
			return;
		}
		body = CG_DeathFor( cent );
		// the scripts leave a body behind: draw the death once, on that
		if ( es->number < MAX_CLIENTS && CG_HasBody( es ) ) {
			return;
		}
		if ( body->choice.legs ) {
			memset( &pose, 0, sizeof( pose ) );
			pose.legs = body->choice.legs;
			pose.torso = body->choice.torso ? body->choice.torso : body->choice.legs;
			pose.legsStart = pose.torsoStart = body->time;
			pose.legsBlend = pose.torsoBlend = 1.0f;
			CG_AddCharacter( cent, &body->body, &pose, cent->lerpAngles[YAW], NULL, qfalse );
		}
		return;
	}

	p = CG_CharacterForClient( es->clientNum );
	CG_AnimInput( cent, &p->live, &in );
	BG_PlayerAnimTrack( &animScript, &p->track, &in, cg.time );
	// RF_THIRD_PERSON: the view does not show it
	bodyRenderfx = CG_BodyShadowOnly( es->number, cg.snap->ps.clientNum, cg.renderingThirdPerson,
		CG_RayTracing() ) ? RF_THIRD_PERSON : 0;
	if ( !bodyRenderfx
			&& !CG_BodyShown( es->number, cg.snap->ps.clientNum, cg.renderingThirdPerson ) ) {
		return;
	}
	if ( p->action && p->actionTime == cg.time ) {
		BG_PlayerAnimAction( &animScript, &p->track, p->action, cg.time );
		p->action = PAA_NONE;
	}
	BG_PlayerAnimTurn( &p->track, &in, cent->lerpAngles[PITCH], cg.time );
	BG_PlayerAnimPose( &animScript, &p->track, cg.time, CG_AnimTime, &pose );
	BG_PlayerAnimPace( &p->track, &pose, cg.time, CG_MoveSpeed );
	BG_PlayerAnimBlend( &p->track, &pose, cg.time, CG_MoveSpeed );
	// in a seat or on a gun the walking pose is tracked but not shown
	if ( CG_AddSeated( cent, &p->live, &p->track, &in ) ) {
		return;
	}
	if ( CG_AddGunner( cent, &p->live ) ) {
		return;
	}
	BG_PlayerAnimBones( &p->track, in.eFlags, in.yaw, cent->lerpAngles[PITCH], &turn );
	CG_AddCharacter( cent, &p->live, &pose, p->track.legsYaw, &turn, p->firedTime == cg.time );
}

#endif // STANDALONE
