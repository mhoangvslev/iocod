/*
===========================================================================
g_vehicle_gun.c  --  vehicles a player mans like a gun: the Flak 88

The player state carries the mount as for a map's machine gun (bg_turret.h),
so client and server agree that the gunner neither moves nor uses their own
weapon.  The places to stand are what was measured in the stock game.
===========================================================================
*/
#ifdef STANDALONE

#include "g_local.h"
#include "g_scr.h"
#include "g_hitbox.h"
#include "g_vehicle_def.h"
#include "g_vehicle_gun.h"
#include "g_sound.h"
#include "g_fx.h"
#include "../qcommon/bg_vehicle_gun.h"
#include "../qcommon/bg_weapon_cod1.h"
#include "../qcommon/bg_turret.h"
#include "../qcommon/xmodel_file.h"

#define MAX_VEHICLE_GUNS	16
#define AIM_RANGE			8192
#define TURN_RATE			20		// degrees a second, if the file names none

typedef struct {
	gentity_t		*ent;
	turretArcs_t	arcs;			// where the gunner may look
	float			turnLimit;		// the gun either side of how it was placed
	vec3_t			savedOrigin;	// where the gunner got on from
	vec3_t			pivot;			// the barrel's, forward, left and up of the gun
	float			rate;
	int				spinSound;
	char			stopSound[MAX_QPATH];
	qboolean		turning;
	weaponDef_t		wd;				// what it fires
	int				readyTime;		// when it is loaded again
} vehicleGun_t;

static vehicleGun_t	guns[MAX_VEHICLE_GUNS];

static void G_VehicleGunThink( gentity_t *ent );
static void Leave( gentity_t *ent );

static vehicleGun_t *GunOf( const gentity_t *ent ) {
	int	i;

	for ( i = 0; i < MAX_VEHICLE_GUNS; i++ ) {
		if ( guns[i].ent == ent && ent->inuse && ent->think == G_VehicleGunThink ) {
			return &guns[i];
		}
	}
	return NULL;
}

// a tag of the gun's model with the turret at rest and then aimed by aim,
// or nothing if it has none
static void ModelTag( gentity_t *ent, const char *name, const vec3_t aim, vec3_t out ) {
	static xmBone_t	bones[XMODEL_MAX_BONES];
	const xmBone_t	*bind;
	int				i, numBones;

	VectorClear( out );
	bind = G_ModelBones( G_ModelIndex( ent->model ), &numBones );
	if ( !bind ) {
		return;
	}
	memcpy( bones, bind, sizeof( *bones ) * numBones );
	XModel_RestTurret( bones, numBones );
	if ( aim ) {
		XModel_AimGun( bones, numBones, aim );
	}
	for ( i = 0; i < numBones; i++ ) {
		if ( !Q_stricmp( bones[i].name, name ) ) {
			VectorCopy( bones[i].wTrans, out );
		}
	}
}

void G_InitVehicleGun( gentity_t *vehicle, const char *vehicleType, float harc ) {
	vehicleDef_t	def;
	vehicleGun_t	*gun = NULL;
	int				i;

	vehicle->s.otherEntityNum = ENTITYNUM_NONE;	// nobody on it
	if ( !vehicleType[0] || !G_LoadVehicleDef( vehicleType, &def )
			|| Q_stricmp( def.type, "artillery" ) || !def.turretWeapon[0] ) {
		return;
	}
	for ( i = 0; i < MAX_VEHICLE_GUNS && !gun; i++ ) {
		if ( !guns[i].ent || guns[i].ent == vehicle || !GunOf( guns[i].ent ) ) {
			gun = &guns[i];
		}
	}
	if ( !gun ) {
		G_Printf( "too many vehicle guns\n" );
		return;
	}
	gun->ent = vehicle;
	gun->arcs.left = Com_Clamp( 0, 180, def.turretHorizSpanLeft );
	gun->arcs.right = Com_Clamp( 0, 180, def.turretHorizSpanRight );
	gun->arcs.top = Com_Clamp( 0, 180, def.turretVertSpanUp );
	gun->arcs.bottom = Com_Clamp( 0, 180, def.turretVertSpanDown );
	// a map may hold the gun to less than its file does, not the view
	gun->turnLimit = harc > 0 && harc < 180 ? harc : 180;
	gun->rate = def.turretRotRate > 0 ? def.turretRotRate : TURN_RATE;
	gun->spinSound = def.turretSpinSnd[0] ? G_SoundIndex( def.turretSpinSnd ) : 0;
	Q_strncpyz( gun->stopSound, def.turretStopSnd, sizeof( gun->stopSound ) );
	gun->turning = qfalse;
	gun->readyTime = 0;
	if ( !BG_ParseWeaponDef( def.turretWeapon, &gun->wd ) ) {
		memset( &gun->wd, 0, sizeof( gun->wd ) );
	}
	ModelTag( vehicle, "tag_barrel", NULL, gun->pivot );
	VectorClear( vehicle->s.angles2 );	// the aim, from the way it was placed
	vehicle->r.ownerNum = ENTITYNUM_NONE;	// the gunner
	vehicle->think = G_VehicleGunThink;
	vehicle->nextthink = level.time + 1;
}

gentity_t *G_VehicleGunAimedAt( gentity_t *player ) {
	gclient_t	*client = player->client;
	vec3_t		eye, end, forward;
	trace_t		tr;
	int			i;

	if ( !client || player->health <= 0 || client->ps.pm_type != PM_NORMAL
			|| client->ps.groundEntityNum == ENTITYNUM_NONE || BG_TurretEntity( &client->ps )
			|| client->grenade.state != GRENADE_READY ) {
		return NULL;
	}
	VectorCopy( client->ps.origin, eye );
	eye[2] += client->ps.viewheight;
	AngleVectors( client->ps.viewangles, forward, NULL, NULL );
	VectorMA( eye, VEHICLE_GUN_RANGE, forward, end );
	// what is looked at is the collision hull, which is clip brushes
	trap_Trace( &tr, eye, NULL, NULL, end, player->s.number, MASK_SOLID | CONTENTS_PLAYERCLIP );
	if ( tr.fraction >= 1.0f ) {
		return NULL;
	}
	for ( i = 0; i < MAX_VEHICLE_GUNS; i++ ) {
		gentity_t	*ent = guns[i].ent;

		if ( ent && GunOf( ent ) && ent->hull && ent->hull->s.number == tr.entityNum
				&& ent->r.ownerNum == ENTITYNUM_NONE ) {
			return ent;
		}
	}
	return NULL;
}

// a point given forward, left and up of the turret, in the world
static void FromGun( const gentity_t *ent, float forward, float left, float up, vec3_t out ) {
	vec3_t	axis[3], angles;

	VectorCopy( ent->s.angles, angles );
	angles[YAW] += ent->s.angles2[YAW];
	AnglesToAxis( angles, axis );
	VectorMA( ent->r.currentOrigin, forward, axis[0], out );
	VectorMA( out, left, axis[1], out );
	VectorMA( out, up, axis[2], out );
}

static void MovePlayer( gentity_t *player, const vec3_t origin ) {
	gclient_t	*client = player->client;

	VectorCopy( origin, client->ps.origin );
	VectorClear( client->ps.velocity );
	BG_PlayerStateToEntityState( &client->ps, &player->s, qfalse );
	VectorCopy( origin, player->r.currentOrigin );
	trap_LinkEntity( player );
}

// there at once, not sliding
static void PutPlayer( gentity_t *player, const vec3_t origin ) {
	player->client->ps.eFlags ^= EF_TELEPORT_BIT;
	MovePlayer( player, origin );
}

// where the gunner stands: 24 to the right of tag_player, as in the stock game
static void GunnerPlace( gentity_t *ent, vec3_t out ) {
	vec3_t	tag;

	ModelTag( ent, "tag_player", NULL, tag );
	FromGun( ent, tag[0], tag[1] - 24, tag[2], out );
}

void G_VehicleGunHint( gentity_t *player ) {
	gentity_t	*gun = G_VehicleGunAimedAt( player );

	BG_TurretHint( &player->client->ps, gun ? gun->s.number : 0, 0 );
}

void G_VehicleGunMount( gentity_t *vehicle, gentity_t *player ) {
	vehicleGun_t	*gun = GunOf( vehicle );
	gclient_t		*client = player->client;
	vec3_t			origin;

	if ( !gun || !client || vehicle->r.ownerNum != ENTITYNUM_NONE ) {
		return;
	}
	VectorCopy( client->ps.origin, gun->savedOrigin );
	vehicle->r.ownerNum = player->s.number;
	vehicle->s.otherEntityNum = player->s.number;
	BG_TurretMount( &client->ps, vehicle->s.number, TURRET_STAND, vehicle->s.angles[YAW],
		&gun->arcs );
	GunnerPlace( vehicle, origin );
	PutPlayer( player, origin );
	// the scripts' seat 1 is the gunner's place
	G_Scr_VehicleNotify( vehicle, "activated", 1, player );
}

int G_VehicleGunDismount( gentity_t *player ) {
	gclient_t		*client = player->client;
	vehicleGun_t	*gun;
	vec3_t			mins = { -15, -15, 0 }, maxs = { 15, 15, 70 };
	vec3_t			tag, start, end;
	trace_t			tr;
	int				num;

	num = client ? BG_TurretEntity( &client->ps ) : 0;
	gun = num ? GunOf( &g_entities[num] ) : NULL;
	if ( !gun || gun->ent->r.ownerNum != player->s.number ) {
		return qfalse;
	}
	BG_TurretDismount( &client->ps );
	Leave( gun->ent );
	if ( player->health > 0 && client->ps.pm_type == PM_NORMAL ) {
		// behind the gun and to its right, on what is under that
		ModelTag( gun->ent, "tag_player", NULL, tag );
		FromGun( gun->ent, tag[0] - 5, tag[1] - 36, 48, start );
		VectorCopy( start, end );
		end[2] -= 128;
		trap_Trace( &tr, start, mins, maxs, end, player->s.number, MASK_PLAYERSOLID );
		PutPlayer( player, tr.startsolid ? gun->savedOrigin : tr.endpos );
	}
	G_Scr_VehicleNotify( gun->ent, "deactivated", 0, player );
	return qtrue;
}

// where the gun would point to hit what is under the gunner's crosshair
static void WantedAim( const vehicleGun_t *gun, const gentity_t *player, vec3_t aim ) {
	gentity_t	*ent = gun->ent;
	vec3_t		eye, end, forward, pivot, toward;
	trace_t		tr;

	BG_VehicleGunEye( ent->r.currentOrigin, ent->s.angles[YAW] + ent->s.angles2[YAW], eye );
	AngleVectors( player->client->ps.viewangles, forward, NULL, NULL );
	VectorMA( eye, AIM_RANGE, forward, end );
	trap_Trace( &tr, eye, NULL, NULL, end, player->s.number, MASK_SHOT );
	FromGun( ent, gun->pivot[0], gun->pivot[1], gun->pivot[2], pivot );
	VectorSubtract( tr.endpos, pivot, toward );
	vectoangles( toward, aim );
	aim[PITCH] = Com_Clamp( -gun->arcs.top, gun->arcs.bottom, AngleNormalize180( aim[PITCH] ) );
	aim[YAW] = AngleSubtract( aim[YAW], ent->s.angles[YAW] );
	aim[YAW] = Com_Clamp( -gun->turnLimit, gun->turnLimit, aim[YAW] );
}

// turn toward the gunner's aim no faster than the gun can, and take them along
static void Turn( vehicleGun_t *gun, gentity_t *player ) {
	gentity_t	*ent = gun->ent;
	float		step = gun->rate * ( level.time - level.previousTime ) * 0.001f;
	qboolean	turning = qfalse;
	vec3_t		aim, origin;
	int			i;

	WantedAim( gun, player, aim );
	for ( i = PITCH; i <= YAW; i++ ) {
		// the short way round, but not through where it cannot point
		float	left = i == YAW && gun->turnLimit < 180 ? aim[i] - ent->s.angles2[i]
			: AngleSubtract( aim[i], ent->s.angles2[i] );

		if ( fabs( left ) > 0.25f ) {
			turning = qtrue;
		}
		ent->s.angles2[i] = AngleNormalize180( ent->s.angles2[i] + Com_Clamp( -step, step, left ) );
	}
	GunnerPlace( ent, origin );
	MovePlayer( player, origin );
	ent->s.loopSound = turning ? gun->spinSound : 0;
	if ( turning ) {
		ent->r.svFlags |= SVF_BROADCAST;
	}
	if ( gun->turning && !turning && gun->stopSound[0] ) {
		char	command[MAX_STRING_CHARS];

		if ( G_SoundCommand( command, sizeof( command ), gun->stopSound, ent->s.number,
				ent->r.currentOrigin ) ) {
			trap_SendServerCommand( -1, command );
		}
	}
	gun->turning = turning;
}

// nobody is on it: it stays as it points, in silence
static void Leave( gentity_t *ent ) {
	vehicleGun_t	*gun = GunOf( ent );

	ent->r.ownerNum = ENTITYNUM_NONE;
	ent->s.otherEntityNum = ENTITYNUM_NONE;
	ent->s.loopSound = 0;
	if ( gun ) {
		gun->turning = qfalse;
	}
}

static void G_VehicleGunThink( gentity_t *ent ) {
	gentity_t	*player;

	ent->nextthink = level.time + 1;
	if ( ent->r.ownerNum == ENTITYNUM_NONE ) {
		return;
	}
	player = &g_entities[ent->r.ownerNum];
	if ( !player->inuse || !player->client || player->client->pers.connected != CON_CONNECTED
			|| BG_TurretEntity( &player->client->ps ) != ent->s.number ) {
		// gone, or spawned anew
		Leave( ent );
		G_Scr_VehicleNotify( ent, "deactivated", 0, player );
	} else if ( player->health <= 0 || player->client->ps.pm_type != PM_NORMAL ) {
		G_VehicleGunDismount( player );
	} else {
		vehicleGun_t	*gun = GunOf( ent );

		Turn( gun, player );
		// the scripts answer with FireTurret
		if ( ( player->client->buttons & BUTTON_ATTACK ) && level.time >= gun->readyTime ) {
			G_Scr_EntityNotify( ent, "turret_fire", NULL );
		}
	}
}

qboolean G_VehicleGunReady( gentity_t *vehicle ) {
	vehicleGun_t	*gun = GunOf( vehicle );

	return gun && level.time >= gun->readyTime;
}

int G_VehicleGunFireTime( gentity_t *vehicle ) {
	vehicleGun_t	*gun = GunOf( vehicle );
	int				left = gun ? gun->readyTime - level.time : 0;

	// short of the whole fire time, which the scripts' reload HUD has no picture for
	return left <= 0 ? 0 : MIN( left, (int)( gun->wd.fireTime * 1000 ) - 1 );
}

qboolean G_VehicleGunFire( gentity_t *vehicle ) {
	vehicleGun_t	*gun = GunOf( vehicle );
	gentity_t		*player, *shell;
	vec3_t			tag, muzzle, angles, forward, still = { 0, 0, 0 };
	vec3_t			axis[3];
	char			command[MAX_STRING_CHARS];
	missile_t		m;

	if ( !gun || vehicle->r.ownerNum == ENTITYNUM_NONE || level.time < gun->readyTime
			|| !gun->wd.weaponType[0] ) {
		return qfalse;
	}
	player = &g_entities[vehicle->r.ownerNum];
	gun->readyTime = level.time + (int)( gun->wd.fireTime * 1000 );

	// the tag is turned already, so it goes by the way the gun was placed
	ModelTag( vehicle, "tag_flash", vehicle->s.angles2, tag );
	AnglesToAxis( vehicle->s.angles, axis );
	VectorMA( vehicle->r.currentOrigin, tag[0], axis[0], muzzle );
	VectorMA( muzzle, tag[1], axis[1], muzzle );
	VectorMA( muzzle, tag[2], axis[2], muzzle );
	VectorSet( angles, vehicle->s.angles2[PITCH],
		vehicle->s.angles[YAW] + vehicle->s.angles2[YAW], 0 );
	AngleVectors( angles, forward, NULL, NULL );

	BG_WeaponMissile( &gun->wd, forward, still, &m );
	shell = G_Spawn();
	shell->classname = "rocket_projectile";
	shell->nextthink = level.time + m.fuseMsec;
	shell->think = G_ExplodeMissile;
	shell->s.eType = ET_MISSILE;
	shell->r.svFlags = SVF_USE_CURRENT_ORIGIN;
	shell->s.weapon = BG_MissileWeapon( gun->wd.weaponType );
	G_FxMissile( shell, &gun->wd );
	shell->r.ownerNum = player->s.number;
	shell->parent = player;
	shell->damage = gun->wd.damage;
	shell->splashDamage = m.inner;
	shell->splashMinDamage = m.outer;
	shell->splashRadius = m.radius;
	shell->methodOfDeath = MOD_PROJECTILE;
	shell->splashMethodOfDeath = MOD_PROJECTILE_SPLASH;
	shell->clipmask = MASK_SHOT;
	shell->s.pos.trType = TR_LINEAR;
	shell->s.pos.trTime = level.time;
	VectorCopy( muzzle, shell->s.pos.trBase );
	VectorCopy( m.velocity, shell->s.pos.trDelta );
	SnapVector( shell->s.pos.trDelta );
	VectorCopy( muzzle, shell->r.currentOrigin );
	// the stock game mixes two whistles; the first is played here
	if ( gun->wd.projectileSoundBlend1[0] ) {
		shell->s.loopSound = G_SoundIndex( gun->wd.projectileSoundBlend1 );
		shell->r.svFlags |= SVF_BROADCAST;
	}
	trap_LinkEntity( shell );

	G_FxPlay( G_FxRegister( gun->wd.worldFlashEffect ), muzzle, forward );
	if ( G_SoundCommand( command, sizeof( command ), gun->wd.fireSound, vehicle->s.number,
			muzzle ) ) {
		trap_SendServerCommand( -1, command );
	}
	return qtrue;
}

#endif
