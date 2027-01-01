// Draws another player from the models the server's character script gave them
// (CS_CHARACTERS): the body, posed as mp/playeranim.script says for what the
// player is doing, and the head, gear and weapon skinned on that pose.
#include "cg_local.h"

#ifdef STANDALONE

#include "../game/bg_character.h"
#include "../game/bg_playeranim.h"

#define	ANIM_SCRIPT_SIZE	65536
#define	DEATH_KEEP_TIME		7000	// a body is gone by then (BodySink)
#define	SEEN_GAP			500		// not drawn for this long: what we knew is old

typedef struct {
	character_t	character;
	qhandle_t	models[CHARACTER_MAX_PARTS];
} cgModels_t;

// a death: which animation, since when, and who died holding what
typedef struct {
	qboolean			valid;
	int					clientNum;
	int					death;			// the server's death animation, 0..2
	int					startTime;
	int					lastSeen;
	playerAnimChoice_t	choice;
	cgModels_t			body;
} cgDeath_t;

// a player as last seen alive
typedef struct {
	char				text[MAX_INFO_STRING];	// CS_CHARACTERS as last read
	cgModels_t			live;
	playerAnimTrack_t	track;
} cgPlayer_t;

static cgPlayer_t			players[MAX_CLIENTS];
static cgDeath_t			clientDeaths[MAX_CLIENTS];	// each client's latest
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
		memset( &clientDeaths[clientNum], 0, sizeof( clientDeaths[clientNum] ) );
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

// the death this dead player or body shows; NULL if it has no character
static cgDeath_t *CG_DeathFor( const centity_t *cent ) {
	const entityState_t	*es = &cent->currentState;
	cgDeath_t			*body = &bodies[es->number];
	cgDeath_t			*latest;
	cgPlayer_t			*p;
	playerAnimState_t	state;
	int					death = ( es->legsAnim & ~ANIM_TOGGLEBIT ) / 2;

	if ( body->valid && body->clientNum == es->clientNum && body->death == death
		&& cg.time >= body->lastSeen && cg.time - body->lastSeen < SEEN_GAP ) {
		body->lastSeen = cg.time;
		return body;
	}

	p = CG_CharacterForClient( es->clientNum );
	latest = &clientDeaths[es->clientNum];
	if ( latest->valid && latest->death == death && cg.time >= latest->startTime
		&& cg.time - latest->startTime < DEATH_KEEP_TIME ) {
		// the dying player's death, carried on by the body
		*body = *latest;
	} else {
		qboolean justDied = p->track.seenTime && cg.time >= p->track.seenTime
			&& cg.time - p->track.seenTime < SEEN_GAP;

		memset( body, 0, sizeof( *body ) );
		body->valid = qtrue;
		body->clientNum = es->clientNum;
		body->death = death;
		body->body.character = p->live.character;
		if ( justDied ) {
			// how they were moving before the shot pushed them
			state = p->track.state;
			body->startTime = cg.time;
		} else {
			// died out of sight: lying there already
			playerAnimTrack_t	seen;
			playerAnimInput_t	in;

			memset( &seen, 0, sizeof( seen ) );
			CG_AnimInput( cent, &body->body, &in );
			BG_PlayerAnimTrack( &animScript, &seen, &in, cg.time );
			state = seen.state;
			body->startTime = cg.time - 100000;
		}
		state.weapon = body->body.character.weapon;
		state.weaponClass = body->body.character.weaponClass;
		BG_PlayerAnimDeath( &animScript, &state, death, es->clientNum, &body->choice );
		if ( justDied ) {
			*latest = *body;
		}
	}
	// its own models: the player may be back and drawn alive meanwhile
	CG_RegisterCharacter( &body->body, MAX_CLIENTS + es->number );
	body->lastSeen = cg.time;
	return body;
}

// a body in this snapshot that shows this player's death
static qboolean CG_HasBody( const entityState_t *player ) {
	int i;

	for ( i = 0; i < cg.snap->numEntities; i++ ) {
		const entityState_t *es = &cg.snap->entities[i];

		if ( es->eType == ET_PLAYER && es->number >= MAX_CLIENTS
			&& es->clientNum == player->clientNum && ( es->eFlags & EF_DEAD )
			&& ( es->legsAnim & ~ANIM_TOGGLEBIT ) / 2
				== ( player->legsAnim & ~ANIM_TOGGLEBIT ) / 2 ) {
			return qtrue;
		}
	}
	return qfalse;
}

// an animation's length in msec
static int CG_AnimTime( const char *name ) {
	qhandle_t	anim = trap_R_RegisterXAnim( name );
	int			rate = trap_R_XAnimFramerate( anim );

	return rate > 0 ? trap_R_XAnimNumFrames( anim ) * 1000 / rate : 0;
}

// an animation and its frame, since start; looping or held on the last frame
static qhandle_t CG_AnimFrame( const char *name, int start, qboolean loop, float *frame ) {
	qhandle_t	anim;
	int			frames;
	float		f;

	*frame = 0.0f;
	anim = trap_R_RegisterXAnim( name );
	frames = trap_R_XAnimNumFrames( anim );
	if ( frames > 1 ) {
		f = ( cg.time - start ) * 0.001f * trap_R_XAnimFramerate( anim );
		if ( loop ) {
			f = fmod( f, frames );
		} else if ( f > frames - 1 ) {
			f = frames - 1;
		}
		*frame = f;
	}
	return anim;
}

static void CG_AddCharacter( const centity_t *cent, const cgModels_t *m,
		const char *legs, int legsStart, qboolean legsLoop,
		const char *torso, int torsoStart, qboolean torsoLoop ) {
	refEntity_t	ent;
	vec3_t		angles;
	qhandle_t	legsAnim, torsoAnim;
	float		legsFrame, torsoFrame;
	int			i;

	if ( !m->character.numParts || !m->models[0] ) {
		return;
	}
	legsAnim = CG_AnimFrame( legs, legsStart, legsLoop, &legsFrame );
	torsoAnim = CG_AnimFrame( torso, torsoStart, torsoLoop, &torsoFrame );
	trap_R_UpdateXModelPose( m->models[0], legsAnim, legsFrame, torsoAnim, torsoFrame );

	memset( &ent, 0, sizeof( ent ) );
	ent.reType = RT_MODEL;
	ent.renderfx = RF_LIGHTING_ORIGIN;
	VectorCopy( cent->lerpOrigin, ent.origin );
	VectorCopy( cent->lerpOrigin, ent.oldorigin );
	VectorCopy( cent->lerpOrigin, ent.lightingOrigin );
	VectorClear( angles );
	angles[YAW] = cent->lerpAngles[YAW];
	AnglesToAxis( angles, ent.axis );

	for ( i = 0; i < m->character.numParts; i++ ) {
		if ( !m->models[i] ) {
			continue;
		}
		if ( i ) {
			trap_R_AttachXModelPose( m->models[i], m->models[0], m->character.parts[i].tag );
		}
		ent.hModel = m->models[i];
		trap_R_AddRefEntityToScene( &ent );
	}
}

void CG_DrawCharacter( centity_t *cent ) {
	const entityState_t	*es = &cent->currentState;
	// your own body is drawn by the client; only watch how you move, for your death
	qboolean			own = es->number == cg.snap->ps.clientNum;
	playerAnimInput_t	in;
	playerAnimPose_t	pose;
	cgPlayer_t			*p;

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
			CG_AddCharacter( cent, &body->body,
				body->choice.legs, body->startTime, qfalse,
				body->choice.torso ? body->choice.torso : body->choice.legs,
				body->startTime, qfalse );
		}
		return;
	}

	p = CG_CharacterForClient( es->clientNum );
	bodies[es->number].valid = qfalse;
	CG_AnimInput( cent, &p->live, &in );
	BG_PlayerAnimTrack( &animScript, &p->track, &in, cg.time );
	if ( own ) {
		return;
	}
	BG_PlayerAnimPose( &animScript, &p->track, cg.time, CG_AnimTime, &pose );
	CG_AddCharacter( cent, &p->live, pose.legs, pose.legsStart, pose.legsLoop,
		pose.torso, pose.torsoStart, pose.torsoLoop );
}

#endif // STANDALONE
