// mp/playeranim.script: which animation a player's body plays.
//
//   DEFINES      set <condition> <name> = <value> AND <value> ...
//   ANIMATIONS   STATE COMBAT { <movetype> { <conditions> { <commands> } } }
//   EVENTS       <event> { <conditions> { <commands> } }
//
// Conditions are separated by commas and all hold; values joined by AND are
// alternatives.  A command is one line, "both <anim>" or "legs <anim> torso
// <anim>", and a block with several offers a choice.
#include "../qcommon/q_shared.h"
#include "bg_public.h"
#include "bg_playeranim.h"
#include "../qcommon/bg_vehicle_seat.h"

#ifdef STANDALONE

// below this speed a player is standing still
#define PA_STILL_SPEED		10.0f

#define PA_MAX_SETS			32
#define PA_MAX_SET_VALUES	32

enum {
	PAC_NEVER,			// about something not drawn yet: firing and the like
	PAC_DEFAULT,
	PAC_WEAPONS,
	PAC_WEAPONCLASS,
	PAC_POSITION,
	PAC_STRAFING,
	PAC_MOVETYPE,
	PAC_MOUNTED,
	PAC_VEHICLE,
	PAC_MOTION
};

static const char *listNames[PAL_NUM_LISTS] = {
	"idle", "idlecr", "idleprone", "walk", "walkbk", "walkcr", "walkcrbk",
	"walkprone", "walkpronebk", "run", "runbk", "runcr", "runcrbk",
	"climbup", "climbdown",
	"jump", "jumpbk", "land", "death",
	"fireweapon", "meleeattack", "reload", "dropweapon"
};

typedef struct {
	int		type;
	char	name[MAX_QPATH];
	int		numValues;
	short	values[PA_MAX_SET_VALUES];
} paSet_t;

typedef struct {
	playerAnimScript_t	*script;
	char				*p;
	paSet_t				sets[PA_MAX_SETS];
	int					numSets;
	qboolean			full;
} paParser_t;

static int PA_ConditionType( const char *s ) {
	if ( !Q_stricmp( s, "default" ) )			return PAC_DEFAULT;
	if ( !Q_stricmp( s, "weapons" ) )			return PAC_WEAPONS;
	if ( !Q_stricmp( s, "weaponclass" ) )		return PAC_WEAPONCLASS;
	if ( !Q_stricmp( s, "weapon_position" ) )	return PAC_POSITION;
	if ( !Q_stricmp( s, "strafing" ) )			return PAC_STRAFING;
	if ( !Q_stricmp( s, "movetype" ) )			return PAC_MOVETYPE;
	if ( !Q_stricmp( s, "mounted" ) )			return PAC_MOUNTED;
	if ( !Q_stricmp( s, "vehicle" ) )			return PAC_VEHICLE;
	if ( !Q_stricmp( s, "vehicle_motion" ) )	return PAC_MOTION;
	return PAC_NEVER;
}

static int PA_ListForName( const char *s, int first, int end ) {
	int i;

	for ( i = first; i < end; i++ ) {
		if ( !Q_stricmp( s, listNames[i] ) ) {
			return i;
		}
	}
	return -1;
}

// an offset into the script's strings, which holds each one once, in lower case
static int PA_String( paParser_t *pa, const char *s ) {
	playerAnimScript_t	*sc = pa->script;
	int					i, len = strlen( s ) + 1;

	for ( i = 0; i < sc->numChars; i += strlen( sc->strings + i ) + 1 ) {
		if ( !Q_stricmp( sc->strings + i, s ) ) {
			return i;
		}
	}
	if ( sc->numChars + len > PA_MAX_STRINGS ) {
		pa->full = qtrue;
		return -1;
	}
	Q_strncpyz( sc->strings + sc->numChars, s, len );
	Q_strlwr( sc->strings + sc->numChars );
	i = sc->numChars;
	sc->numChars += len;
	return i;
}

// the next token, without a trailing comma; *comma says whether it had one
static const char *PA_Token( paParser_t *pa, qboolean newLines, qboolean *comma ) {
	static char	token[MAX_TOKEN_CHARS];
	int			len;

	Q_strncpyz( token, COM_ParseExt( &pa->p, newLines ), sizeof( token ) );
	len = strlen( token );
	if ( comma ) {
		*comma = qfalse;
	}
	if ( len && token[len - 1] == ',' ) {
		token[len - 1] = '\0';
		if ( comma ) {
			*comma = qtrue;
		}
	}
	return token;
}

// skips to the brace closing the one already read
static void PA_SkipBraced( paParser_t *pa ) {
	int depth = 1;

	while ( depth ) {
		const char *token = PA_Token( pa, qtrue, NULL );

		if ( !token[0] ) {
			return;
		}
		if ( !strcmp( token, "{" ) ) {
			depth++;
		} else if ( !strcmp( token, "}" ) ) {
			depth--;
		}
	}
}

static void PA_AddValue( paParser_t *pa, playerAnimCondition_t *cond, int string ) {
	playerAnimScript_t *sc = pa->script;

	if ( sc->numValues >= PA_MAX_VALUES || string < 0 ) {
		pa->full = qtrue;
		return;
	}
	sc->values[sc->numValues++] = string;
	cond->numValues++;
}

// a value, or the values of the DEFINES set it names
static void PA_AddNamedValue( paParser_t *pa, playerAnimCondition_t *cond, const char *name ) {
	int i, j;

	for ( i = 0; i < pa->numSets; i++ ) {
		if ( pa->sets[i].type == cond->type && !Q_stricmp( pa->sets[i].name, name ) ) {
			for ( j = 0; j < pa->sets[i].numValues; j++ ) {
				PA_AddValue( pa, cond, pa->sets[i].values[j] );
			}
			return;
		}
	}
	PA_AddValue( pa, cond, PA_String( pa, name ) );
}

// "set <condition> <name> = a AND b", after "set"
static void PA_ParseSet( paParser_t *pa ) {
	paSet_t		scratch, *set;
	const char	*token;

	set = pa->numSets < PA_MAX_SETS ? &pa->sets[pa->numSets++] : &scratch;
	memset( set, 0, sizeof( *set ) );
	set->type = PA_ConditionType( PA_Token( pa, qfalse, NULL ) );
	Q_strncpyz( set->name, PA_Token( pa, qfalse, NULL ), sizeof( set->name ) );
	while ( ( token = PA_Token( pa, qfalse, NULL ) )[0] ) {
		if ( !strcmp( token, "=" ) || !Q_stricmp( token, "AND" ) ) {
			continue;
		}
		if ( set->numValues < PA_MAX_SET_VALUES ) {
			set->values[set->numValues++] = PA_String( pa, token );
		}
	}
}

// the conditions of a block, from its first token to its brace
static void PA_ParseConditions( paParser_t *pa, playerAnimBlock_t *block, const char *token,
		qboolean comma ) {
	playerAnimScript_t		*sc = pa->script;
	playerAnimCondition_t	*cond = NULL;

	block->firstCondition = sc->numConditions;
	while ( token[0] && strcmp( token, "{" ) ) {
		if ( !cond ) {
			if ( sc->numConditions >= PA_MAX_CONDITIONS ) {
				pa->full = qtrue;
				PA_SkipBraced( pa );
				return;
			}
			cond = &sc->conditions[sc->numConditions++];
			cond->type = PA_ConditionType( token );
			cond->firstValue = sc->numValues;
			cond->numValues = 0;
			block->numConditions++;
		} else if ( Q_stricmp( token, "AND" ) ) {
			PA_AddNamedValue( pa, cond, token );
		}
		if ( comma ) {
			cond = NULL;
		}
		token = PA_Token( pa, qtrue, &comma );
	}
}

// the command lines of a block, up to its closing brace
static void PA_ParseCommands( paParser_t *pa, playerAnimBlock_t *block ) {
	playerAnimScript_t	*sc = pa->script;
	const char			*token;

	block->firstCommand = sc->numCommands;
	while ( ( token = PA_Token( pa, qtrue, NULL ) )[0] && strcmp( token, "}" ) ) {
		playerAnimCommand_t	cmd = { -1, -1, 0 };

		// one line: parts and their options
		while ( token[0] ) {
			qboolean	legs = !Q_stricmp( token, "both" ) || !Q_stricmp( token, "legs" );
			qboolean	torso = !Q_stricmp( token, "both" ) || !Q_stricmp( token, "torso" );

			if ( legs || torso ) {
				int name = PA_String( pa, PA_Token( pa, qfalse, NULL ) );

				if ( legs ) {
					cmd.legs = name;
				}
				if ( torso ) {
					cmd.torso = name;
				}
			} else if ( !Q_stricmp( token, "duration" ) ) {
				cmd.duration = atoi( PA_Token( pa, qfalse, NULL ) );
			}
			token = PA_Token( pa, qfalse, NULL );
		}

		if ( cmd.legs < 0 && cmd.torso < 0 ) {
			continue;		// turret animations
		}
		if ( sc->numCommands >= PA_MAX_COMMANDS ) {
			pa->full = qtrue;
			continue;
		}
		sc->commands[sc->numCommands++] = cmd;
		block->numCommands++;
	}
}

// the blocks of a movement type or event, after its opening brace
static void PA_ParseList( paParser_t *pa, int list ) {
	playerAnimScript_t	*sc = pa->script;
	const char			*token;
	qboolean			comma;

	while ( ( token = PA_Token( pa, qtrue, &comma ) )[0] && strcmp( token, "}" ) ) {
		playerAnimBlock_t *block;

		if ( sc->numBlocks >= PA_MAX_BLOCKS ) {
			pa->full = qtrue;
			PA_SkipBraced( pa );
			return;
		}
		block = &sc->blocks[sc->numBlocks++];
		memset( block, 0, sizeof( *block ) );
		block->list = list;
		PA_ParseConditions( pa, block, token, comma );
		PA_ParseCommands( pa, block );
	}
}

// names of lists in braces: the movement types of a state, or the events
static void PA_ParseLists( paParser_t *pa, int first, int end ) {
	const char *token;

	while ( ( token = PA_Token( pa, qtrue, NULL ) )[0] && strcmp( token, "}" ) ) {
		int list = PA_ListForName( token, first, end );

		PA_Token( pa, qtrue, NULL );		// {
		if ( list < 0 ) {
			PA_SkipBraced( pa );
		} else {
			PA_ParseList( pa, list );
		}
	}
}

qboolean BG_ParsePlayerAnimScript( playerAnimScript_t *script, const char *text ) {
	static paParser_t	pa;
	const char			*token;

	memset( script, 0, sizeof( *script ) );
	memset( &pa, 0, sizeof( pa ) );
	pa.script = script;
	pa.p = (char *)text;

	COM_BeginParseSession( "playeranim.script" );
	while ( ( token = PA_Token( &pa, qtrue, NULL ) )[0] ) {
		if ( !Q_stricmp( token, "set" ) ) {
			PA_ParseSet( &pa );
		} else if ( !Q_stricmp( token, "STATE" ) ) {
			// players are always in the combat state
			qboolean combat = !Q_stricmp( PA_Token( &pa, qtrue, NULL ), "COMBAT" );

			PA_Token( &pa, qtrue, NULL );	// {
			if ( combat ) {
				PA_ParseLists( &pa, 0, PAL_NUM_MOVETYPES );
			} else {
				PA_SkipBraced( &pa );
			}
		} else if ( !Q_stricmp( token, "EVENTS" ) ) {
			// the rest of the file, with no braces around it
			PA_ParseLists( &pa, PAL_NUM_MOVETYPES, PAL_NUM_LISTS );
		}
	}

	if ( pa.full ) {
		Com_Printf( "WARNING: playeranim.script is too big, part of it is ignored\n" );
	}
	return script->numBlocks > 0;
}

static qboolean PA_ConditionHolds( const playerAnimScript_t *sc, const playerAnimCondition_t *cond,
		const playerAnimState_t *state ) {
	static const char	*strafeNames[] = { "not", "left", "right" };
	const char			*have;
	int					i;

	switch ( cond->type ) {
	case PAC_DEFAULT:
		return qtrue;
	case PAC_WEAPONS:
		have = state->weapon[0] ? state->weapon : "none";
		break;
	case PAC_WEAPONCLASS:
		have = state->weaponClass;
		break;
	case PAC_POSITION:
		have = state->ads ? "ads" : "hip";
		break;
	case PAC_STRAFING:
		have = strafeNames[state->strafe];
		break;
	case PAC_MOVETYPE:
		have = listNames[state->moveType];
		break;
	case PAC_MOUNTED:
		have = state->mounted;
		break;
	case PAC_VEHICLE:
		have = state->vehicle;
		break;
	case PAC_MOTION:
		// vehicles do not drive yet
		have = state->mounted ? "idle" : NULL;
		break;
	default:
		return qfalse;
	}
	if ( !have ) {
		return qfalse;
	}

	for ( i = 0; i < cond->numValues; i++ ) {
		if ( !Q_stricmp( sc->strings + sc->values[cond->firstValue + i], have ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

qboolean BG_PlayerAnimSelect( const playerAnimScript_t *script, int list,
		const playerAnimState_t *state, int variant, playerAnimChoice_t *out ) {
	int i, j;

	memset( out, 0, sizeof( *out ) );
	for ( i = 0; i < script->numBlocks; i++ ) {
		const playerAnimBlock_t		*block = &script->blocks[i];
		const playerAnimCommand_t	*cmd;

		if ( block->list != list ) {
			continue;
		}
		for ( j = 0; j < block->numConditions; j++ ) {
			if ( !PA_ConditionHolds( script, &script->conditions[block->firstCondition + j], state ) ) {
				break;
			}
		}
		if ( j < block->numConditions ) {
			continue;
		}
		if ( !block->numCommands ) {
			return qfalse;
		}
		cmd = &script->commands[block->firstCommand + abs( variant ) % block->numCommands];
		out->legs = cmd->legs < 0 ? NULL : script->strings + cmd->legs;
		out->torso = cmd->torso < 0 ? NULL : script->strings + cmd->torso;
		out->duration = cmd->duration;
		return qtrue;
	}
	return qfalse;
}

void BG_PlayerAnimSeat( int seat, qboolean tank, playerAnimState_t *state ) {
	state->mounted = seat == SEAT_DRIVER ? "vehDriver" : seat == SEAT_GUNNER ? "vehGunner"
		: seat == SEAT_PASSENGER ? "vehPassenger1" : NULL;
	state->vehicle = !state->mounted ? NULL : tank ? "tank" : "jeep";
}

void BG_PlayerAnimMovement( int eFlags, float forward, float right, playerAnimState_t *state ) {
	qboolean	back, moving;

	state->ads = ( eFlags & EF_ADS ) != 0;
	state->strafe = PAS_NOT;
	moving = forward * forward + right * right >= PA_STILL_SPEED * PA_STILL_SPEED;
	// the script never strafes a player who is moving backwards
	back = moving && forward < 0 && -forward >= 0.5f * fabs( right );
	if ( moving && !back && fabs( right ) > fabs( forward ) ) {
		state->strafe = right > 0 ? PAS_RIGHT : PAS_LEFT;
	}

	if ( eFlags & EF_PRONE ) {
		state->moveType = !moving ? PAL_IDLEPRONE : back ? PAL_WALKPRONEBK : PAL_WALKPRONE;
	} else if ( !moving ) {
		state->moveType = ( eFlags & EF_CROUCHING ) ? PAL_IDLECR : PAL_IDLE;
	} else if ( eFlags & EF_CROUCHING ) {
		// a player aiming walks
		if ( state->ads ) {
			state->moveType = back ? PAL_WALKCRBK : PAL_WALKCR;
		} else {
			state->moveType = back ? PAL_RUNCRBK : PAL_RUNCR;
		}
	} else if ( state->ads ) {
		state->moveType = back ? PAL_WALKBK : PAL_WALK;
	} else {
		state->moveType = back ? PAL_RUNBK : PAL_RUN;
	}
}

// not seen for this long: what was known is old
#define PA_SEEN_GAP			500
// a fall this long ends in a landing even without a jump
#define PA_FALL_TIME		300

void BG_PlayerAnimTrack( const playerAnimScript_t *script, playerAnimTrack_t *track,
		const playerAnimInput_t *in, int time ) {
	qboolean			inAir = !in->onGround;
	playerAnimState_t	now;
	vec3_t				angles, forward, right;

	track->climbing = ( in->eFlags & EF_LADDER ) && !in->onGround;
	if ( track->climbing ) {
		inAir = qfalse;		// holding on: neither jumping nor falling
		track->speed = (float)fabs( in->velocity[2] );
	} else {
		track->speed = VectorLength( in->velocity );
	}
	track->stance = in->eFlags & ( EF_CROUCHING | EF_PRONE );
	VectorClear( angles );
	angles[YAW] = in->yaw;
	AngleVectors( angles, forward, right, NULL );
	memset( &now, 0, sizeof( now ) );
	BG_PlayerAnimMovement( in->eFlags, DotProduct( in->velocity, forward ),
		DotProduct( in->velocity, right ), &now );
	if ( track->climbing ) {
		now.moveType = in->velocity[2] < 0 ? PAL_CLIMBDOWN : PAL_CLIMBUP;
		now.strafe = PAS_NOT;
	}
	now.weapon = in->weapon;
	now.weaponClass = in->weaponClass;

	if ( !track->seenTime || time - track->seenTime > PA_SEEN_GAP || time < track->seenTime ) {
		track->event = 0;
		track->action = PAA_NONE;
		track->inAir = inAir;
		track->state = now;
		track->airTime = time;
	}
	track->seenTime = time;
	// the weapon can change in the air; the movement is the one left the ground with
	track->state.weapon = now.weapon;
	track->state.weaponClass = now.weaponClass;
	track->state.ads = now.ads;

	if ( inAir && !track->inAir ) {
		track->airTime = time;
		// going up is a jump; stepping off a ledge is not
		if ( in->velocity[2] > 50 ) {
			int list = ( track->state.moveType == PAL_RUNBK || track->state.moveType == PAL_WALKBK )
				? PAL_JUMPBK : PAL_JUMP;

			if ( BG_PlayerAnimSelect( script, list, &track->state, 0, &track->eventChoice ) ) {
				track->event = PAL_JUMP;
				track->eventTime = time;
			}
		}
	} else if ( !inAir && track->inAir ) {
		if ( ( track->event == PAL_JUMP || time - track->airTime > PA_FALL_TIME )
			&& BG_PlayerAnimSelect( script, PAL_LAND, &now, 0, &track->eventChoice ) ) {
			track->event = PAL_LAND;
			track->eventTime = time;
		} else {
			track->event = 0;
		}
	}
	track->inAir = inAir;
	if ( !inAir ) {
		track->state = now;
	}
}

int BG_PlayerAnimEventAction( int event ) {
	switch ( event ) {
	case EV_FIRE_WEAPON:	return PAA_FIRE;
	case EV_RELOAD_START:	return PAA_RELOAD_START;
	case EV_RELOAD_END:		return PAA_RELOAD_END;
	case EV_MELEE:			return PAA_MELEE;
	case EV_CHANGE_WEAPON:	return PAA_SWITCH;
	default:				return PAA_NONE;
	}
}

void BG_PlayerAnimAction( const playerAnimScript_t *script, playerAnimTrack_t *track,
		int action, int time ) {
	int list, variant = 0;

	if ( !track->seenTime ) {
		return;
	}
	if ( action == PAA_RELOAD_END ) {
		if ( track->action == PAA_RELOAD_START ) {
			track->action = PAA_NONE;
		}
		return;
	}
	switch ( action ) {
	case PAA_FIRE:			list = PAL_FIRE; break;
	case PAA_MELEE:			list = PAL_MELEE; variant = track->meleeCount++; break;
	case PAA_RELOAD_START:	list = PAL_RELOAD; break;
	case PAA_SWITCH:		list = PAL_DROP; break;
	default:				return;
	}
	// a new action ends the last one, even if the script shows nothing for it
	track->action = PAA_NONE;
	if ( BG_PlayerAnimSelect( script, list, &track->state, variant, &track->actionChoice ) ) {
		track->action = action;
		track->actionTime = time;
	}
}

// an event lasts as long as the script says, or as its animation
static int PA_Duration( const playerAnimChoice_t *choice, int (*animTime)( const char *name ) ) {
	const char	*name = choice->legs ? choice->legs : choice->torso;
	int			duration = choice->duration;

	if ( !duration && name ) {
		duration = animTime( name );
	}
	return duration ? duration : PA_POSE_TIME;
}

// the parts an event names replace the movement's, playing once
static void PA_Override( playerAnimPose_t *pose, const playerAnimChoice_t *choice, int start ) {
	if ( choice->legs ) {
		pose->legs = choice->legs;
		pose->legsStart = start;
		pose->legsLoop = qfalse;
	}
	if ( choice->torso ) {
		pose->torso = choice->torso;
		pose->torsoStart = start;
		pose->torsoLoop = qfalse;
	}
}

void BG_PlayerAnimPose( const playerAnimScript_t *script, playerAnimTrack_t *track,
		int time, int (*animTime)( const char *name ), playerAnimPose_t *pose ) {
	playerAnimChoice_t	move;

	if ( !BG_PlayerAnimSelect( script, track->state.moveType, &track->state, 0, &move )
		|| !move.legs ) {
		move.legs = "pb_stand_alert";
		move.torso = NULL;
	}
	pose->legs = move.legs;
	pose->torso = move.torso ? move.torso : move.legs;
	pose->legsStart = pose->torsoStart = 0;
	pose->legsLoop = pose->torsoLoop = qtrue;

	// a jump is held until the ground; landings and weapon actions run out
	if ( track->event == PAL_LAND
		&& time - track->eventTime >= PA_Duration( &track->eventChoice, animTime ) ) {
		track->event = 0;
	}
	if ( track->action
		&& time - track->actionTime >= PA_Duration( &track->actionChoice, animTime ) ) {
		track->action = PAA_NONE;
	}
	if ( track->event ) {
		PA_Override( pose, &track->eventChoice, track->eventTime );
	}
	// over the jump for the torso, but the legs stay with the jump
	if ( track->action ) {
		playerAnimChoice_t action = track->actionChoice;

		if ( track->event ) {
			action.legs = NULL;
		}
		PA_Override( pose, &action, track->actionTime );
	}
}

qboolean BG_PlayerAnimSawDeath( const playerAnimTrack_t *track, int deathTime ) {
	// the client draws a little behind the server, and stops tracking at death;
	// a track seen later belongs to the next life
	return track->seenTime && track->seenTime <= deathTime + 100
		&& deathTime - track->seenTime < PA_SEEN_GAP;
}

qboolean BG_PlayerAnimDeath( const playerAnimScript_t *script, const playerAnimState_t *state,
		int death, int clientNum, playerAnimChoice_t *out ) {
	// the three numbers reach all of a longer list through the client number
	return BG_PlayerAnimSelect( script, PAL_DEATH, state, death + 3 * clientNum, out );
}

int BG_PlayerStanceFlags( int pmFlags, int buttons ) {
	int flags = 0;

	if ( pmFlags & PMF_PRONE ) {
		flags = EF_PRONE;
	} else if ( pmFlags & PMF_DUCKED ) {
		flags = EF_CROUCHING;
	}
	if ( buttons & ( BUTTON_ADS | BUTTON_WALKING ) ) {
		flags |= EF_ADS;
	}
	return flags;
}

#endif // STANDALONE

float BG_PlayerAnimSpeed( float distance, int numFrames, int frameRate ) {
	int length = numFrames > 1 && frameRate > 0 ? ( numFrames - 1 ) * 1000 / frameRate : 0;

	return length ? (float)( (int)distance * 1000 / length ) : 0.0f;
}

// the constants both retail game and cgame modules use
// retail's climbing animations follow the height alone, to four times their speed
#define PA_CLIMB_MAX_RATE	4.0f

static float PA_TrackRate( const playerAnimTrack_t *track, float animSpeed ) {
	float rate;

	if ( !track->climbing || animSpeed <= 0.0f ) {
		return BG_PlayerAnimRate( track->speed, animSpeed );
	}
	rate = track->speed / animSpeed;
	return rate > PA_CLIMB_MAX_RATE ? PA_CLIMB_MAX_RATE : rate;
}

float BG_PlayerAnimRate( float speed, float animSpeed ) {
	float rate, most;

	if ( animSpeed <= 0.0f ) {
		return 1.0f;
	}
	rate = speed / animSpeed;
	if ( rate < 0.1f ) {
		return 0.1f;
	}
	if ( animSpeed > 150.0f ) {
		most = 2.0f;
	} else if ( animSpeed < 20.0f ) {
		most = 3.0f;
	} else {
		most = 3.0f - ( animSpeed - 20.0f ) / 130.0f;
	}
	return rate > most ? most : rate;
}

void BG_PlayerAnimPace( playerAnimTrack_t *track, playerAnimPose_t *pose, int time,
		float (*moveSpeed)( const char *name ) ) {
	int dt = time - track->paceTime;

	// not seen for a while: as if the animations had run all along
	if ( !track->paceTime || dt < 0 || dt > 1000 ) {
		track->legsClock = track->torsoClock = time;
		dt = 0;
	}
	track->paceTime = time;
	if ( pose->legsLoop ) {
		track->legsClock += dt * PA_TrackRate( track, moveSpeed( pose->legs ) );
		pose->legsStart = time - (int)( track->legsClock + 0.5 );
	}
	if ( pose->torsoLoop ) {
		track->torsoClock += dt * PA_TrackRate( track, moveSpeed( pose->torso ) );
		pose->torsoStart = time - (int)( track->torsoClock + 0.5 );
	}
}

// the times both retail modules use, msec
#define PA_BLEND_MOVE		120
#define PA_BLEND_STOP		250
#define PA_BLEND_IDLE		170
#define PA_BLEND_JUMP		100		// these two are set in the stock script
#define PA_BLEND_LAND		50
#define PA_BLEND_STANCE		400

// how long the change to an animation takes
static int PA_BlendLength( const playerAnimTrack_t *track, const char *from, const char *to,
		qboolean loop, int time, float (*moveSpeed)( const char *name ) ) {
	// whatever changes while the player goes down or gets up ends with that
	if ( track->stanceTime && time - track->stanceTime < PA_BLEND_STANCE ) {
		return PA_BLEND_STANCE - ( time - track->stanceTime );
	}
	if ( !loop ) {
		// a jump or a landing; weapon actions start at once
		return track->event == PAL_JUMP ? PA_BLEND_JUMP
			: track->event == PAL_LAND ? PA_BLEND_LAND : 0;
	}
	if ( moveSpeed( to ) > 0.0f ) {
		return PA_BLEND_MOVE;
	}
	return moveSpeed( from ) > 0.0f ? PA_BLEND_STOP : PA_BLEND_IDLE;
}

void BG_PlayerAnimBlend( playerAnimTrack_t *track, playerAnimPose_t *pose, int time,
		float (*moveSpeed)( const char *name ) ) {
	qboolean	seen = track->blendTime && time >= track->blendTime
		&& time - track->blendTime <= 1000;
	int			i;

	if ( track->stance != track->blendStance ) {
		track->blendStance = track->stance;
		// not for one seen for the first time
		track->stanceTime = seen ? time : 0;
	}
	for ( i = 0; i < 2; i++ ) {
		const char	*name = i ? pose->torso : pose->legs;
		qboolean	loop = i ? pose->torsoLoop : pose->legsLoop;
		int			at = time - ( i ? pose->torsoStart : pose->legsStart );
		float		done = 1.0f;

		if ( !seen ) {
			track->blend[i].length = 0;
		} else if ( strcmp( name, track->blend[i].name ) ) {
			track->blend[i].from = track->blend[i].name;
			track->blend[i].fromAt = track->blend[i].at;
			track->blend[i].fromLoop = track->blend[i].loop;
			track->blend[i].start = time;
			track->blend[i].length = PA_BlendLength( track, track->blend[i].name, name, loop,
				time, moveSpeed );
		}
		track->blend[i].name = name;
		track->blend[i].at = at;
		track->blend[i].loop = loop;
		if ( time - track->blend[i].start < track->blend[i].length ) {
			done = (float)( time - track->blend[i].start ) / track->blend[i].length;
		}
		if ( i ) {
			pose->torsoBlend = done;
			pose->fromTorso = track->blend[i].from;
			pose->fromTorsoTime = track->blend[i].fromAt;
			pose->fromTorsoLoop = track->blend[i].fromLoop;
		} else {
			pose->legsBlend = done;
			pose->fromLegs = track->blend[i].from;
			pose->fromLegsTime = track->blend[i].fromAt;
			pose->fromLegsLoop = track->blend[i].fromLoop;
		}
	}
	track->blendTime = time;
}

#ifdef STANDALONE

// how fast the legs and the chest, and the chest's pitch, swing
#define PA_SWING_SPEED		0.2f
#define PA_PITCH_SPEED		0.15f

static float PA_Wrap( float angle ) {
	angle = (float)fmod( angle + 180.0f, 360.0f );
	return ( angle < 0 ? angle + 360.0f : angle ) - 180.0f;
}

// toward dest, once it is more than tolerance away, never more than most behind
static void PA_Swing( float *angle, qboolean *swinging, float dest, float tolerance,
		float most, float speed, int dt ) {
	float d, step;

	if ( !*swinging ) {
		if ( fabs( PA_Wrap( *angle - dest ) ) <= tolerance ) {
			return;
		}
		*swinging = qtrue;
	}
	d = PA_Wrap( dest - *angle );
	step = (float)fabs( d ) * 0.05f;
	step = dt * ( step > 0.5f ? step : 0.5f ) * speed;
	if ( fabs( d ) <= step ) {
		*angle = dest;
		*swinging = qfalse;
	} else {
		*angle += d > 0 ? step : -step;
	}
	d = PA_Wrap( dest - *angle );
	if ( d > most ) {
		*angle = dest - most;
	} else if ( d < -most ) {
		*angle = dest + most;
	}
}

void BG_PlayerAnimTurn( playerAnimTrack_t *track, const playerAnimInput_t *in,
		float pitch, int time ) {
	float		yaw = in->yaw, moveDir = 0, torso, torsoMost = 90, legs, tilt;
	float		speed = (float)sqrt( in->velocity[0] * in->velocity[0]
		+ in->velocity[1] * in->velocity[1] );
	qboolean	prone = ( in->eFlags & EF_PRONE ) != 0;
	int			dt = time - track->turnTime;

	// which way they move, from the way they face: backing is facing away
	if ( in->onGround && speed > 5 && !track->climbing ) {
		moveDir = PA_Wrap( (float)( atan2( in->velocity[1], in->velocity[0] )
			* 180.0 / M_PI ) - yaw );
		if ( fabs( moveDir ) > 90.5f ) {
			moveDir = PA_Wrap( moveDir + 180 );
		}
		moveDir = moveDir > 90 ? 90 : moveDir < -90 ? -90 : moveDir;
	}

	torso = yaw + 0.3f * moveDir;
	if ( prone || ( in->eFlags & EF_ADS ) ) {
		torso = yaw;
	} else if ( track->action == PAA_FIRE ) {
		torso = yaw;
		torsoMost = 45;
	}
	// a strafe has an animation of its own
	legs = track->state.strafe ? yaw : yaw + moveDir;

	tilt = track->climbing ? 0.0f : PA_Wrap( pitch ) * 0.6f;
	tilt = tilt > 45 ? 45 : tilt < -45 ? -45 : tilt;

	// not seen for a while: there already
	if ( !track->turnTime || dt < 0 || dt > 1000 ) {
		track->turnTime = time;
		track->legsYaw = legs;
		track->torsoYaw = torso;
		track->torsoPitch = tilt;
		track->legsSwinging = track->torsoSwinging = track->pitchSwinging = qfalse;
		return;
	}
	track->turnTime = time;

	if ( speed >= PA_STILL_SPEED ) {
		track->legsSwinging = track->torsoSwinging = qtrue;
	}
	PA_Swing( &track->torsoYaw, &track->torsoSwinging, torso, 0, torsoMost,
		PA_SWING_SPEED, dt );
	if ( prone ) {
		track->legsYaw = legs;
		track->legsSwinging = qfalse;
	} else {
		if ( track->state.strafe ) {
			track->legsSwinging = qfalse;
		}
		PA_Swing( &track->legsYaw, &track->legsSwinging, legs,
			track->legsSwinging || track->state.strafe ? 0.0f : 40.0f, 150,
			PA_SWING_SPEED, dt );
	}
	PA_Swing( &track->torsoPitch, &track->pitchSwinging, tilt, 0, 45, PA_PITCH_SPEED, dt );
}

static void PA_Bone( playerAnimBones_t *bones, int bone, float pitch, float yaw ) {
	bones->angles[bone][PITCH] = pitch;
	bones->angles[bone][YAW] = yaw;
}

// how the retail game module shares a lean out: positive is to the right
static void PA_Lean( playerAnimBones_t *bones, int eFlags, float lean, float twist ) {
	float c = ( 2.0f - (float)fabs( lean ) ) * lean;
	float most = 46.25f * c, roll;

	if ( eFlags & EF_PRONE ) {
		bones->angles[PAB_BACK_LOW][YAW] -= 1.2f * most;
		bones->angles[PAB_BACK_LOW][ROLL] = 0.3f * most;
		bones->angles[PAB_BACK_MID][YAW] -= 0.2f * most;
		bones->angles[PAB_BACK_MID][ROLL] = 0.2f * most;
		bones->angles[PAB_BACK_UP][YAW] += most;
		bones->angles[PAB_BACK_UP][ROLL] = -0.2f * most;
		bones->angles[PAB_HEAD][ROLL] = -0.15f * most;
		bones->offset[1] -= 2.5f * c;
		if ( c * sin( twist * M_PI / 180.0 ) > 0 ) {
			bones->offset[1] -= 16.0f * c * ( 1.0f - (float)cos( twist * M_PI / 180.0 ) );
		}
		return;
	}
	if ( lean < 0 ) {
		roll = 1.25f * most;
	} else {
		roll = ( ( eFlags & EF_CROUCHING ) ? 1.5f : 0.8f ) * most;
	}
	bones->angles[PAB_BACK_LOW][ROLL] = 0.5f * roll;
	bones->angles[PAB_BACK_MID][ROLL] = 0.5f * roll;
	bones->angles[PAB_BACK_UP][ROLL] = -0.6f * roll;
	bones->angles[PAB_HEAD][ROLL] = -0.3f * roll;
	bones->angles[PAB_ORIGIN][ROLL] = 3.75f * c;
	bones->offset[1] -= 2.5f * c;
}

// the shares the retail game module gives each bone
void BG_PlayerAnimBones( const playerAnimTrack_t *track, int eFlags, float yaw, float pitch,
		float lean, playerAnimBones_t *bones ) {
	float	twist = PA_Wrap( track->torsoYaw - track->legsYaw );
	float	look = PA_Wrap( yaw - track->torsoYaw );
	float	tilt = track->torsoPitch;

	memset( bones, 0, sizeof( *bones ) );
	pitch = PA_Wrap( pitch );
	if ( eFlags & EF_PRONE ) {
		float radians = (float)( twist * M_PI / 180.0 );

		tilt = PA_Wrap( tilt ) * ( tilt > 0 ? 0.5f : 0.25f );
		PA_Bone( bones, PAB_BACK_MID, 0, 0.1f * twist );
		PA_Bone( bones, PAB_BACK_UP, tilt, 0.8f * twist );
		bones->offset[0] = -( 1.0f - (float)cos( radians ) ) * 24.0f;
		bones->offset[1] = -12.0f * (float)sin( radians );
	} else {
		PA_Bone( bones, PAB_BACK_LOW, 0.2f * tilt, 0.4f * twist );
		PA_Bone( bones, PAB_BACK_MID, 0.3f * tilt, 0.4f * twist );
		PA_Bone( bones, PAB_BACK_UP, 0.5f * tilt, 0.2f * twist );
	}
	PA_Bone( bones, PAB_NECK, 0.3f * ( pitch - tilt ), 0.3f * look );
	PA_Bone( bones, PAB_HEAD, 0.7f * ( pitch - tilt ), 0.7f * look );
	PA_Lean( bones, eFlags, lean, twist );
}

#endif // STANDALONE

int BG_PlayerAnimLength( int numFrames, int frameRate ) {
	// a single frame is a pose, with no length of its own
	return frameRate > 0 && numFrames > 1 ? numFrames * 1000 / frameRate : 0;
}

float BG_PlayerAnimFrame( int time, int start, qboolean loop, int numFrames, int frameRate ) {
	float frame;

	if ( numFrames <= 1 ) {
		return 0.0f;
	}
	frame = ( time - start ) * 0.001f * frameRate;
	if ( loop ) {
		return fmod( frame, numFrames );
	}
	return frame > numFrames - 1 ? numFrames - 1 : frame;
}
