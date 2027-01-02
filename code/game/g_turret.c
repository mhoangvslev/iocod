/*
===========================================================================
g_turret.c  --  machine guns fixed to a map (misc_mg42, misc_turret)

Read from the stock United Offensive game module; see docs/map-guns.md.
A player who uses one stands behind it and aims and fires it instead of the
weapon they hold.  Their own weapon waits, and is not changed.
===========================================================================
*/
#ifdef STANDALONE

#include "g_local.h"
#include "g_scr.h"
#include "g_hitbox.h"
#include "g_fx.h"
#include "g_sound.h"
#include "../qcommon/bg_weapon_cod1.h"
#include "../qcommon/bg_turret.h"
#include "g_turret.h"

#define MAX_TURRET_RETURN	200.0f	// an empty gun swings back, degrees a second

typedef struct {
	gentity_t		*ent;
	char			weapon[MAX_QPATH];
	weaponDef_t		wd;
	turretArcs_t	arcs;
	turretStance_t	stance;
	turretHeat_t	heat;
	int				damage;
	float			restPitch;		// where it lies with nobody on it
	// what the gunner gets back
	vec3_t			savedOrigin, savedAngles;
	int				savedStance;
} turret_t;

static turret_t	turrets[MAX_TURRETS];

static void G_TurretThink( gentity_t *ent );

static turret_t *TurretOf( const gentity_t *ent ) {
	int	i;

	if ( !ent || !ent->inuse || !BG_IsTurret( &ent->s ) ) {
		return NULL;
	}
	i = ent->s.generic1 - 1;
	return i >= 0 && i < MAX_TURRETS && turrets[i].ent == ent ? &turrets[i] : NULL;
}

// the gun's tag with it aimed so, in the world
static qboolean TagOrigin( const gentity_t *ent, const vec3_t aim, const char *tag, vec3_t out ) {
	static xmBone_t	bones[XMODEL_MAX_BONES];
	const xmBone_t	*bind;
	vec3_t			axis[3];
	int				i, numBones;

	VectorCopy( ent->r.currentOrigin, out );
	bind = G_ModelBones( ent->s.modelindex, &numBones );
	if ( !bind ) {
		return qfalse;
	}
	memcpy( bones, bind, sizeof( *bones ) * numBones );
	XModel_AimGun( bones, numBones, aim );
	for ( i = 0; i < numBones; i++ ) {
		if ( !Q_stricmp( bones[i].name, tag ) ) {
			AnglesToAxis( ent->s.angles, axis );
			VectorMA( out, bones[i].wTrans[0], axis[0], out );
			VectorMA( out, bones[i].wTrans[1], axis[1], out );
			VectorMA( out, bones[i].wTrans[2], axis[2], out );
			return qtrue;
		}
	}
	return qfalse;
}

// with nobody on it, the butt comes down until it rests on something
static float RestPitch( gentity_t *ent ) {
	vec3_t	aim, from, to;
	trace_t	tr;

	VectorClear( aim );
	for ( aim[PITCH] = 0; aim[PITCH] >= -90; aim[PITCH] -= 3 ) {
		if ( !TagOrigin( ent, aim, "tag_aim", from ) || !TagOrigin( ent, aim, "tag_butt", to ) ) {
			return 0;
		}
		trap_Trace( &tr, from, NULL, NULL, to, ent->s.number, MASK_SOLID );
		if ( tr.fraction < 1.0f ) {
			return aim[PITCH];
		}
	}
	return -90;
}

// the clips for a gunner with their feet at this height
static qboolean GunnerPose( const turret_t *t, float feet, const vec3_t tag, gunnerPose_t *pose ) {
	return BG_GunnerPose( t->stance, ( t->ent->s.eFlags & EF_FIRING ) != 0,
		t->ent->s.angles2[YAW], feet - tag[2], G_AnimDelta, pose );
}

qboolean G_TurretGunnerPose( const gentity_t *player, gunnerPose_t *pose, float *bodyYaw ) {
	turret_t	*t;
	vec3_t		tag;
	int			num = player->client ? BG_TurretEntity( &player->client->ps ) : 0;

	t = num ? TurretOf( &g_entities[num] ) : NULL;
	if ( !t || !TagOrigin( t->ent, t->ent->s.angles2, "tag_weapon", tag )
			|| !GunnerPose( t, player->client->ps.origin[2], tag, pose ) ) {
		return qfalse;
	}
	*bodyYaw = t->ent->s.angles[YAW] + t->ent->s.angles2[YAW] + pose->yaw;
	return qtrue;
}

// The gunner goes round with the gun: at tag_weapon, moved as their clips say,
// keeping their height unless there is ground above it.
static void PlaceGunner( const turret_t *t, gentity_t *player ) {
	gentity_t	*ent = t->ent;
	vec3_t		start, end;
	trace_t		tr;
	gunnerPose_t	pose;

	if ( !TagOrigin( ent, ent->s.angles2, "tag_weapon", start ) ) {
		return;
	}
	if ( GunnerPose( t, player->client->ps.origin[2], start, &pose ) ) {
		float	yaw = DEG2RAD( ent->s.angles[YAW] + ent->s.angles2[YAW] );

		start[0] += pose.offset[0] * cos( yaw ) - pose.offset[1] * sin( yaw );
		start[1] += pose.offset[0] * sin( yaw ) + pose.offset[1] * cos( yaw );
	}
	VectorCopy( start, end );
	start[2] = ent->r.currentOrigin[2];
	end[2] = player->client->ps.origin[2];
	if ( start[2] > end[2] ) {
		trap_Trace( &tr, start, NULL, NULL, end, player->s.number, MASK_PLAYERSOLID );
		if ( !tr.startsolid && tr.fraction < 1.0f ) {
			end[2] = tr.endpos[2];
		}
	}
	VectorCopy( end, player->client->ps.origin );
	VectorClear( player->client->ps.velocity );
	VectorCopy( end, player->r.currentOrigin );
	BG_PlayerStateToEntityState( &player->client->ps, &player->s, qfalse );
	trap_LinkEntity( player );
}

static void Release( turret_t *t ) {
	gentity_t	*ent = t->ent;

	ent->r.ownerNum = ENTITYNUM_NONE;
	ent->s.otherEntityNum = ENTITYNUM_NONE;
	ent->s.eFlags &= ~EF_FIRING;
}

void G_TurretDismount( gentity_t *player ) {
	gclient_t	*client = player->client;
	turret_t	*t;

	if ( !client || !BG_TurretEntity( &client->ps ) ) {
		return;
	}
	t = TurretOf( &g_entities[BG_TurretEntity( &client->ps )] );
	BG_TurretDismount( &client->ps );
	if ( !t || t->ent->r.ownerNum != player->s.number ) {
		return;
	}
	if ( player->health > 0 && client->ps.pm_type == PM_NORMAL ) {
		VectorCopy( t->savedOrigin, client->ps.origin );
		client->ps.origin[2] += 1;
		client->ps.pm_flags = ( client->ps.pm_flags & ~( PMF_DUCKED | PMF_PRONE ) )
			| t->savedStance;
		client->ps.eFlags ^= EF_TELEPORT_BIT;
		SetClientViewAngle( player, t->savedAngles );
		BG_PlayerStateToEntityState( &client->ps, &player->s, qtrue );
		VectorCopy( client->ps.origin, player->r.currentOrigin );
		trap_LinkEntity( player );
	}
	Release( t );
	G_Scr_EntityNotify( t->ent, "deactivated", player );
}

qboolean G_TurretCanUse( gentity_t *ent, gentity_t *player, vec3_t aimPoint ) {
	turret_t	*t = TurretOf( ent );
	gclient_t	*client = player->client;
	vec3_t		eye, forward;
	trace_t		tr;

	if ( !t || !client || ent->r.ownerNum != ENTITYNUM_NONE || player->health <= 0
			|| client->ps.pm_type != PM_NORMAL || BG_TurretEntity( &client->ps )
			|| client->grenade.state != GRENADE_READY ) {
		return qfalse;
	}
	TagOrigin( ent, ent->s.angles2, "tag_aim", aimPoint );
	VectorCopy( client->ps.origin, eye );
	eye[2] += client->ps.viewheight;
	AngleVectors( client->ps.viewangles, forward, NULL, NULL );
	if ( !BG_TurretCanUse( eye, forward, client->ps.origin,
			client->ps.groundEntityNum != ENTITYNUM_NONE, ent->r.currentOrigin, aimPoint,
			ent->s.angles[YAW], &t->arcs ) ) {
		return qfalse;
	}
	trap_Trace( &tr, eye, NULL, NULL, aimPoint, player->s.number, MASK_SOLID );
	return tr.fraction >= 1.0f;
}

static void Use_Turret( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	turret_t	*t = TurretOf( ent );
	gclient_t	*client;
	vec3_t		aimPoint, aim, view;

	(void)other;
	if ( !t || !activator || !G_TurretCanUse( ent, activator, aimPoint ) ) {
		return;
	}
	client = activator->client;
	VectorCopy( client->ps.origin, t->savedOrigin );
	VectorCopy( client->ps.viewangles, t->savedAngles );
	t->savedStance = client->ps.pm_flags & ( PMF_DUCKED | PMF_PRONE );

	ent->r.ownerNum = activator->s.number;
	ent->s.otherEntityNum = activator->s.number;
	BG_TurretMount( &client->ps, ent->s.number, t->stance, ent->s.angles[YAW], &t->arcs );
	client->ps.eFlags ^= EF_TELEPORT_BIT;

	// the view comes inside the gun's arcs, and the gun to the view
	BG_TurretAim( client->ps.viewangles, ent->s.angles[YAW], &t->arcs, aim );
	VectorSet( view, aim[PITCH], AngleNormalize180( ent->s.angles[YAW] + aim[YAW] ), 0 );
	SetClientViewAngle( activator, view );
	VectorCopy( aim, ent->s.angles2 );
	PlaceGunner( t, activator );
	G_Scr_EntityNotify( ent, "activated", activator );
}

static void Fire( turret_t *t, gentity_t *player ) {
	gentity_t	*ent = t->ent;
	vec3_t		pivot, flash, muzzle, angles, forward;

	// bullets start on the line of sight, as far out as the muzzle
	if ( !TagOrigin( ent, ent->s.angles2, "tag_player", pivot )
			|| !TagOrigin( ent, ent->s.angles2, "tag_flash", flash ) ) {
		return;
	}
	VectorSet( angles, ent->s.angles2[PITCH], ent->s.angles[YAW] + ent->s.angles2[YAW], 0 );
	AngleVectors( angles, forward, NULL, NULL );
	VectorMA( pivot, Distance( pivot, flash ), forward, muzzle );
	G_AddEvent( ent, EV_FIRE_WEAPON, 0 );
	G_FireTurretBullet( player, ent, muzzle, flash, angles, t->damage, &t->wd );
}

// back to where it was placed, with nobody on it
static void SwingBack( turret_t *t, float step ) {
	gentity_t	*ent = t->ent;
	float		goal[2] = { t->restPitch, 0 };
	int			i;

	for ( i = PITCH; i <= YAW; i++ ) {
		float	off = goal[i] - ent->s.angles2[i];

		ent->s.angles2[i] += Com_Clamp( -step, step, off );
	}
}

static void G_TurretThink( gentity_t *ent ) {
	turret_t	*t = TurretOf( ent );
	gentity_t	*player = NULL;
	int			msec = level.time - level.previousTime;
	int			events;

	ent->nextthink = level.time + 1;
	if ( !t ) {
		return;
	}
	if ( ent->r.ownerNum != ENTITYNUM_NONE ) {
		player = &g_entities[ent->r.ownerNum];
		if ( !player->inuse || !player->client || player->client->pers.connected != CON_CONNECTED
				|| BG_TurretEntity( &player->client->ps ) != ent->s.number ) {
			Release( t );	// gone or spawned anew
			G_Scr_EntityNotify( ent, "deactivated", player );
			player = NULL;
		} else if ( player->health <= 0 || player->client->ps.pm_type != PM_NORMAL ) {
			G_TurretDismount( player );
			player = NULL;
		}
	}
	if ( player ) {
		BG_TurretAim( player->client->ps.viewangles, ent->s.angles[YAW], &t->arcs,
			ent->s.angles2 );
		PlaceGunner( t, player );
	} else {
		SwingBack( t, MAX_TURRET_RETURN * msec * 0.001f );
	}

	events = BG_TurretStep( &t->heat, BG_WeaponFireMsec( &t->wd ), t->wd.fireHeat,
		t->wd.cooldownRate, player && ( player->client->buttons & BUTTON_ATTACK ), msec );
	if ( events & TURRET_SHOT ) {
		ent->s.eFlags |= EF_FIRING;
		Fire( t, player );
	} else if ( !player || !( player->client->buttons & BUTTON_ATTACK ) || t->heat.overheated ) {
		ent->s.eFlags &= ~EF_FIRING;
	}
	if ( events & TURRET_OVERHEATED ) {
		char	command[MAX_STRING_CHARS];

		// the stock client picks this one of its two overheat sounds for a map gun
		if ( G_SoundCommand( command, sizeof( command ), "mg_overheat_vehicle",
				ent->s.number, ent->r.currentOrigin ) ) {
			trap_SendServerCommand( -1, command );
		}
		G_Scr_EntityNotify( ent, "overheating", player );
	}
}

const char *G_TurretWeaponName( const gentity_t *ent ) {
	turret_t	*t = TurretOf( ent );

	return t ? t->weapon : NULL;
}

float G_TurretHeat( const gentity_t *ent ) {
	turret_t	*t = TurretOf( ent );

	return t ? Com_Clamp( 0, 1, t->heat.heat ) : 0;
}

qboolean G_TurretOverheating( const gentity_t *ent ) {
	turret_t	*t = TurretOf( ent );

	return t && t->heat.overheated;
}

// an arc the map does not give is the weapon file's
static float Arc( const char *key, float fromWeapon ) {
	float	arc;

	if ( !G_SpawnFloat( key, "0", &arc ) ) {
		arc = fromWeapon;
	}
	return Com_Clamp( 0, 180, arc );
}

void SP_turret( gentity_t *ent ) {
	turret_t	*t = NULL;
	char		*name;
	int			i;

	for ( i = 0; i < MAX_TURRETS && !t; i++ ) {
		if ( !turrets[i].ent || !turrets[i].ent->inuse || turrets[i].ent == ent
				|| turrets[i].ent->think != G_TurretThink ) {
			t = &turrets[i];
		}
	}
	G_SpawnString( "weaponinfo", "", &name );
	if ( !t || !name[0] || !ent->model ) {
		G_Printf( "%s at %s: %s\n", ent->classname, vtos( ent->s.origin ),
			t ? "no weaponinfo or model" : "too many machine guns" );
		G_FreeEntity( ent );
		return;
	}
	memset( t, 0, sizeof( *t ) );
	if ( !BG_ParseWeaponDef( name, &t->wd ) ) {
		G_Printf( "%s: no weapon file '%s'\n", ent->classname, name );
		G_FreeEntity( ent );
		return;
	}
	t->ent = ent;
	Q_strncpyz( t->weapon, name, sizeof( t->weapon ) );
	t->stance = !Q_stricmp( t->wd.stance, "prone" ) ? TURRET_PRONE :
		!Q_stricmp( t->wd.stance, "duck" ) ? TURRET_CROUCH : TURRET_STAND;
	t->arcs.left = Arc( "leftarc", t->wd.leftArc );
	t->arcs.right = Arc( "rightarc", t->wd.rightArc );
	t->arcs.top = Arc( "toparc", t->wd.topArc );
	t->arcs.bottom = Arc( "bottomarc", t->wd.bottomArc );
	if ( !G_SpawnInt( "damage", "0", &t->damage ) ) {
		t->damage = t->wd.damage;
	}

	// the stock script draws the heat bar only for a gun that is alive
	ent->health = BG_TurretHealth( ent->health );
	ent->s.eType = ET_GENERAL;
	ent->s.modelindex = G_ModelIndex( ent->model );
	ent->s.generic1 = t - turrets + 1;
	ent->s.otherEntityNum = ENTITYNUM_NONE;
	ent->r.ownerNum = ENTITYNUM_NONE;
	VectorSet( ent->r.mins, -32, -32, 0 );
	VectorSet( ent->r.maxs, 32, 32, 56 );
	G_SetOrigin( ent, ent->s.origin );
	VectorCopy( ent->s.angles, ent->s.apos.trBase );
	VectorCopy( ent->s.angles, ent->r.currentAngles );
	// what cgame needs to draw it: weapon, reticle, its size, hint and arcs
	trap_SetConfigstring( CS_TURRETS + (int)( t - turrets ), va( "w\\%s\\r\\%s\\s\\%g\\h\\%s\\i\\%s\\f\\%s\\a\\%g %g %g %g",
		t->weapon, t->wd.reticleCenter, t->wd.reticleCenterSize, t->wd.useHintString,
		t->wd.anims.idleAnim, t->wd.anims.fireAnim,
		t->arcs.left, t->arcs.right, t->arcs.top, t->arcs.bottom ) );
	// what cgame plays at the muzzle with each shot, for others and for the gunner
	ent->s.frame = G_FxRegister( t->wd.worldFlashEffect );
	ent->s.modelindex2 = G_FxRegister( t->wd.viewFlashEffect );
	trap_LinkEntity( ent );

	t->restPitch = RestPitch( ent );
	ent->s.angles2[PITCH] = t->restPitch;
	ent->use = Use_Turret;
	ent->think = G_TurretThink;
	ent->nextthink = level.time + 1;
}

#endif
