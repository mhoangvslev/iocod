/*
===========================================================================
g_hitbox.c -- bullets against players' skeletons

Retail traces bullets with trap_LocationalTrace: against each player, the
engine tests the box of every bone of the posed models, and the map it is given
says which body part wins when a path crosses several (a rifle takes the head
behind an arm; a pistol takes the arm).  A bullet which touches no box passes
through.  Here the game module poses the players itself, from the same script
and animations cgame draws them with, and only those a bullet comes near.
===========================================================================
*/
#ifdef STANDALONE

#include "g_local.h"
#include "g_hitloc.h"
#include "g_hitbox.h"
#include "g_penetrate.h"
#include "g_turret.h"
#include "bg_character.h"
#include "bg_playeranim.h"
#include "../qcommon/xmodel_file.h"
#include "../qcommon/xanim_file.h"

#define	ANIM_SCRIPT_SIZE	65536
#define	MAX_HITBOX_ANIMS	512
// how near a bullet must pass to the middle of a player to be worth posing them
#define	PLAYER_REACH		96.0f

// a part of a player: its bind pose and boxes, read once
typedef struct {
	qboolean		read;
	int				numBones;		// 0 if it could not be read
	xmBone_t		*bones;
	xmBoneBox_t		*boxes;
} hitModel_t;

typedef struct {
	char				text[MAX_INFO_STRING];	// CS_CHARACTERS as last read
	character_t			character;
	playerAnimTrack_t	track;
	int					action;		// since the last frame, PAA_*
} hitPlayer_t;

// the retail modules' maps, by hit location
static const byte	bulletPriority[HITLOC_NUM] =
	{ 1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0 };
static const byte	riflePriority[HITLOC_NUM] =
	{ 1, 9, 9, 9, 8, 7, 6, 6, 6, 6, 5, 5, 4, 4, 4, 4, 3, 3, 0 };

static hitModel_t			models[MAX_MODELS];
static hitPlayer_t			players[MAX_CLIENTS];
static playerAnimScript_t	animScript;
static qboolean				animScriptRead;

// by 1-based handle, 0 for none
static struct {
	char		name[MAX_QPATH];
	xaAnim_t	*anim;			// NULL if it could not be read
} anims[MAX_HITBOX_ANIMS];
static int		numAnims;

static void *HitAlloc( int size ) {
	void *ptr = malloc( size );

	if ( !ptr ) {
		G_Error( "G_Hitbox: out of memory" );
	}
	return ptr;
}

// a whole file from the game's search path, or NULL; release with free
static byte *ReadFile( const char *path, int *len ) {
	fileHandle_t	f;
	byte			*buf;

	*len = trap_FS_FOpenFile( path, &f, FS_READ );
	if ( !f ) {
		return NULL;
	}
	if ( *len <= 0 ) {
		trap_FS_FCloseFile( f );
		return NULL;
	}
	buf = HitAlloc( *len + 1 );
	trap_FS_Read( buf, *len, f );
	buf[*len] = '\0';
	trap_FS_FCloseFile( f );
	return buf;
}

static const hitModel_t *HitModel( int index ) {
	hitModel_t	*m;
	char		name[MAX_QPATH], lods[XMODEL_MAX_LODS][MAX_QPATH];
	xmBone_t	bones[XMODEL_MAX_BONES];
	xmBoneBox_t	boxes[XMODEL_MAX_BONES];
	vec3_t		mins, maxs;
	xmR_t		r;
	byte		*buf;
	int			len, numLods, numBones = 0;

	if ( index <= 0 || index >= MAX_MODELS ) {
		return NULL;
	}
	m = &models[index];
	if ( m->read ) {
		return m->numBones ? m : NULL;
	}
	m->read = qtrue;

	trap_GetConfigstring( CS_MODELS + index, name, sizeof( name ) );
	buf = ReadFile( name, &len );
	if ( buf ) {
		xmR_init( &r, buf, len );
		if ( XModel_ReadLods( &r, lods, &numLods, mins, maxs ) ) {
			free( buf );
			buf = ReadFile( va( "xmodelparts/%s", lods[0] ), &len );
			if ( buf ) {
				numBones = XModel_ReadParts( buf, len, bones, boxes, XMODEL_MAX_BONES );
			}
		}
		free( buf );
	}
	if ( numBones <= 0 ) {
		G_Printf( "WARNING: no skeleton for '%s', its hits are guessed\n", name );
		return NULL;
	}
	m->numBones = numBones;
	m->bones = HitAlloc( sizeof( *m->bones ) * numBones );
	m->boxes = HitAlloc( sizeof( *m->boxes ) * numBones );
	memcpy( m->bones, bones, sizeof( *m->bones ) * numBones );
	memcpy( m->boxes, boxes, sizeof( *m->boxes ) * numBones );
	return m;
}

const xmBone_t *G_ModelBones( int modelindex, int *numBones ) {
	const hitModel_t	*m = HitModel( modelindex );

	*numBones = m ? m->numBones : 0;
	return m ? m->bones : NULL;
}

static int HitAnim( const char *name ) {
	byte	*buf;
	int		i, len;

	if ( !name || !name[0] ) {
		return 0;
	}
	for ( i = 0; i < numAnims; i++ ) {
		if ( !Q_stricmp( anims[i].name, name ) ) {
			return i + 1;
		}
	}
	if ( numAnims >= MAX_HITBOX_ANIMS ) {
		return 0;
	}
	Q_strncpyz( anims[numAnims].name, name, sizeof( anims[0].name ) );
	buf = ReadFile( va( "xanim/%s", name ), &len );
	anims[numAnims].anim = buf ? XAnim_Read( buf, len, HitAlloc, free ) : NULL;
	free( buf );
	return ++numAnims;
}

qboolean G_AnimDelta( const char *name, vec3_t offset, float *yaw ) {
	int handle = HitAnim( name );

	if ( !handle || !anims[handle - 1].anim ) {
		return qfalse;
	}
	VectorCopy( anims[handle - 1].anim->deltaOffset, offset );
	*yaw = anims[handle - 1].anim->deltaYaw;
	return qtrue;
}

static int AnimTime( const char *name ) {
	int handle = HitAnim( name );

	if ( !handle || !anims[handle - 1].anim ) {
		return 0;
	}
	return BG_PlayerAnimLength( anims[handle - 1].anim->numFrames,
		anims[handle - 1].anim->framerate );
}

static float MoveSpeed( const char *name ) {
	int				handle = HitAnim( name );
	const xaAnim_t	*anim = handle ? anims[handle - 1].anim : NULL;

	return anim ? BG_PlayerAnimSpeed( anim->distance, anim->numFrames, anim->framerate ) : 0.0f;
}

static void EvalAnim( int handle, float frame, xmBone_t *bones, int numBones ) {
	if ( handle > 0 && handle <= numAnims && anims[handle - 1].anim ) {
		XAnim_Eval( anims[handle - 1].anim, frame, bones, numBones );
	}
}

static int AnimFrame( const char *name, int start, qboolean loop, float *frame ) {
	int handle = HitAnim( name );

	*frame = 0.0f;
	if ( handle && anims[handle - 1].anim ) {
		*frame = BG_PlayerAnimFrame( level.time, start, loop, anims[handle - 1].anim->numFrames,
			anims[handle - 1].anim->framerate );
	}
	return handle;
}

// a part of the pose, with what it is crossfading from, as cgame draws it
static void PosePart( const char *name, int start, qboolean loop, const char *from,
		int fromAt, qboolean fromLoop, float blend, xmPosePart_t *part ) {
	memset( part, 0, sizeof( *part ) );
	part->anim = AnimFrame( name, start, loop, &part->frame );
	part->blend = blend;
	if ( blend < 1.0f && from ) {
		part->from = AnimFrame( from, level.time - fromAt, fromLoop, &part->fromFrame );
	}
}

static qboolean IsTarget( const gentity_t *ent ) {
	return ent->inuse && ent->client && ent->client->pers.connected == CON_CONNECTED
		&& ent->client->sess.sessionTeam != TEAM_SPECTATOR
		&& ent->client->ps.pm_type == PM_NORMAL && ent->health > 0;
}

void G_HitboxEvent( const gentity_t *ent, int event ) {
	int action = BG_PlayerAnimEventAction( event );

	// kept for the frame, to follow the movement as it does in cgame
	if ( ent->client && action != PAA_NONE ) {
		players[ent->s.number].action = action;
	}
}

void G_HitboxFrame( void ) {
	playerAnimInput_t	in;
	playerAnimPose_t	pose;
	int					i;

	if ( !animScriptRead ) {
		int		len;
		byte	*text = ReadFile( "mp/playeranim.script", &len );

		animScriptRead = qtrue;
		if ( text && len < ANIM_SCRIPT_SIZE ) {
			BG_ParsePlayerAnimScript( &animScript, (const char *)text );
		}
		free( text );
	}

	for ( i = 0; i < level.maxclients; i++ ) {
		gentity_t	*ent = &g_entities[i];
		hitPlayer_t	*p = &players[i];
		char		text[MAX_INFO_STRING];

		if ( !IsTarget( ent ) ) {
			p->action = PAA_NONE;
			continue;
		}
		trap_GetConfigstring( CS_CHARACTERS + i, text, sizeof( text ) );
		if ( strcmp( text, p->text ) ) {
			Q_strncpyz( p->text, text, sizeof( p->text ) );
			BG_CharacterDecode( p->text, &p->character );
		}
		// as CG_AnimInput reads the entity
		in.eFlags = ent->s.eFlags;
		VectorCopy( ent->s.pos.trDelta, in.velocity );
		in.yaw = ent->s.apos.trBase[YAW];
		in.onGround = ent->s.groundEntityNum != ENTITYNUM_NONE;
		in.weapon = p->character.weapon;
		in.weaponClass = p->character.weaponClass;
		BG_PlayerAnimTrack( &animScript, &p->track, &in, level.time );
		BG_PlayerAnimTurn( &p->track, &in, ent->s.apos.trBase[PITCH], level.time );
		if ( p->action != PAA_NONE ) {
			BG_PlayerAnimAction( &animScript, &p->track, p->action, level.time );
			p->action = PAA_NONE;
		}
		// every frame, as the animations move on whether or not anyone shoots
		BG_PlayerAnimPose( &animScript, &p->track, level.time, AnimTime, &pose );
		BG_PlayerAnimPace( &p->track, &pose, level.time, MoveSpeed );
		BG_PlayerAnimBlend( &p->track, &pose, level.time, MoveSpeed );
	}
}

// the segment tested against one player's posed models, in the space they are
// drawn in: at their origin, turned to their yaw
static void TracePlayer( int clientNum, const vec3_t start, const vec3_t end,
		const byte *priority, xmHit_t *best, const char **boneName ) {
	gentity_t			*ent = &g_entities[clientNum];
	hitPlayer_t			*p = &players[clientNum];
	const hitModel_t	*body = HitModel( p->character.parts[0].model );
	playerAnimPose_t	pose;
	static xmBone_t		posed[XMODEL_MAX_BONES], part[XMODEL_MAX_BONES];
	static char			name[64];
	vec3_t				ends[2], angles, forward, right, up, offset;
	float				yaw;
	xmPosePart_t		legs, torso;
	playerAnimBones_t	turn;
	int					i;
	gunnerPose_t		gunner;

	if ( G_TurretGunnerPose( ent, &gunner, &yaw ) ) {
		int		clips[GUNNER_CLIPS];
		float	frames[GUNNER_CLIPS];

		for ( i = 0; i < GUNNER_CLIPS; i++ ) {
			clips[i] = AnimFrame( gunner.name[i], 0, qtrue, &frames[i] );
		}
		XAnim_WeightedPose( body->bones, body->numBones, EvalAnim, clips, frames, gunner.weight,
			GUNNER_CLIPS, posed );
	} else {
		BG_PlayerAnimPose( &animScript, &p->track, level.time, AnimTime, &pose );
		BG_PlayerAnimPace( &p->track, &pose, level.time, MoveSpeed );
		BG_PlayerAnimBlend( &p->track, &pose, level.time, MoveSpeed );
		PosePart( pose.legs, pose.legsStart, pose.legsLoop, pose.fromLegs, pose.fromLegsTime,
			pose.fromLegsLoop, pose.legsBlend, &legs );
		PosePart( pose.torso, pose.torsoStart, pose.torsoLoop, pose.fromTorso, pose.fromTorsoTime,
			pose.fromTorsoLoop, pose.torsoBlend, &torso );
		XModel_BlendedPlayerPose( body->bones, body->numBones, EvalAnim, &legs, &torso, posed );
		// bent toward the aim, as it is drawn
		BG_PlayerAnimBones( &p->track, ent->s.eFlags, ent->s.apos.trBase[YAW],
			ent->s.apos.trBase[PITCH], &turn );
		XModel_PlayerTurn( posed, body->numBones, &turn );
		yaw = p->track.legsYaw;
	}

	VectorClear( angles );
	angles[YAW] = yaw;
	AngleVectors( angles, forward, right, up );
	for ( i = 0; i < 2; i++ ) {
		VectorSubtract( i ? end : start, ent->r.currentOrigin, offset );
		ends[i][0] = DotProduct( offset, forward );
		ends[i][1] = -DotProduct( offset, right );
		ends[i][2] = DotProduct( offset, up );
	}

	for ( i = 0; i < p->character.numParts; i++ ) {
		const hitModel_t	*m = HitModel( p->character.parts[i].model );
		const xmBone_t		*bones = posed;
		int					bone = best->bone;
		float				fraction = best->fraction;
		int					priorityBefore = best->priority;

		// the weapon never stops a bullet
		if ( !m || !Q_stricmp( p->character.parts[i].tag, "tag_weapon_right" ) ) {
			continue;
		}
		if ( i ) {
			memcpy( part, m->bones, sizeof( *part ) * m->numBones );
			XModel_AttachBones( posed, body->numBones, part, m->numBones,
				p->character.parts[i].tag );
			bones = part;
		}
		XModel_TraceBones( bones, m->boxes, m->numBones, priority, ends[0], ends[1], best );
		if ( best->bone != bone || best->fraction != fraction
				|| best->priority != priorityBefore ) {
			Q_strncpyz( name, bones[best->bone].name, sizeof( name ) );
			*boneName = name;
		}
	}
}

static const byte *PriorityFor( const gentity_t *attacker ) {
	static char		weapon[MAX_QPATH];
	static qboolean	rifle;
	const char		*held = "";
	weaponDef_t		wd;

	if ( attacker->client && attacker->client->currentWeaponSlot >= 0 ) {
		held = attacker->client->weaponSlots[attacker->client->currentWeaponSlot].name;
	}
	if ( Q_stricmp( weapon, held ) ) {
		Q_strncpyz( weapon, held, sizeof( weapon ) );
		rifle = held[0] && BG_ParseWeaponDef( held, &wd ) && wd.rifleBullet;
	}
	return rifle ? riflePriority : bulletPriority;
}

static qboolean PassesNear( const vec3_t start, const vec3_t end, const vec3_t origin ) {
	vec3_t	middle, dir, offset, closest;
	float	length, along;

	VectorCopy( origin, middle );
	middle[2] += 36;
	VectorSubtract( end, start, dir );
	length = VectorNormalize( dir );
	VectorSubtract( middle, start, offset );
	along = DotProduct( offset, dir );
	along = along < 0 ? 0 : along > length ? length : along;
	VectorMA( start, along, dir, closest );
	return Distance( closest, middle ) <= PLAYER_REACH;
}

void G_BulletTrace( trace_t *tr, vec3_t start, vec3_t end, gentity_t *attacker ) {
	const byte	*priority = PriorityFor( attacker );
	qboolean	posed[MAX_CLIENTS];
	xmHit_t		nearest;
	const char	*nearestBone = "";
	int			i, hitClient = -1;

	// their boxes must not stop the bullet: it is their bones that count
	for ( i = 0; i < level.maxclients; i++ ) {
		gentity_t *ent = &g_entities[i];

		posed[i] = ent != attacker && IsTarget( ent ) && ent->r.linked
			&& players[i].character.numParts && HitModel( players[i].character.parts[0].model );
		if ( posed[i] ) {
			trap_UnlinkEntity( ent );
		}
	}
	trap_Trace( tr, start, NULL, NULL, end, attacker->s.number,
		MASK_SHOT | CONTENTS_COD_GLASS );

	XModel_ClearHit( &nearest );
	nearest.fraction = tr->fraction;
	for ( i = 0; i < level.maxclients; i++ ) {
		xmHit_t		hit;
		const char	*bone = "";

		if ( !posed[i] ) {
			continue;
		}
		trap_LinkEntity( &g_entities[i] );
		if ( !PassesNear( start, tr->endpos, g_entities[i].r.currentOrigin ) ) {
			continue;
		}
		XModel_ClearHit( &hit );
		TracePlayer( i, start, end, priority, &hit, &bone );
		if ( hit.bone >= 0 && hit.fraction < nearest.fraction ) {
			nearest = hit;
			nearestBone = bone;
			hitClient = i;
		}
	}

	if ( hitClient >= 0 ) {
		vec3_t dir;

		VectorSubtract( end, start, dir );
		tr->fraction = nearest.fraction;
		VectorMA( start, nearest.fraction, dir, tr->endpos );
		VectorNormalize( dir );
		VectorNegate( dir, tr->plane.normal );
		tr->entityNum = hitClient;
		tr->contents = CONTENTS_BODY;
		tr->surfaceFlags = 0;
		if ( g_debugDamage.integer ) {
			G_Printf( "hitbox: client %i %s (%s)\n", hitClient,
				G_GetHitLocationString( nearest.hitLoc ), nearestBone );
		}
	}
	G_SetTracedHitLoc( hitClient >= 0 ? &g_entities[hitClient] : NULL, tr->endpos,
		nearest.hitLoc );
}

void G_HitboxShutdown( void ) {
	int i;

	for ( i = 0; i < MAX_MODELS; i++ ) {
		free( models[i].bones );
		free( models[i].boxes );
	}
	for ( i = 0; i < numAnims; i++ ) {
		XAnim_Free( anims[i].anim, free );
	}
	memset( models, 0, sizeof( models ) );
	memset( players, 0, sizeof( players ) );
	numAnims = 0;
	animScriptRead = qfalse;
}

#endif // STANDALONE
