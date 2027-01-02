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
#include "../qcommon/bg_turret.h"
#include "../qcommon/xmodel_file.h"

#define MAX_VEHICLE_GUNS	16

typedef struct {
	gentity_t		*ent;
	turretArcs_t	arcs;
	vec3_t			savedOrigin;	// where the gunner got on from
} vehicleGun_t;

static vehicleGun_t	guns[MAX_VEHICLE_GUNS];

static void G_VehicleGunThink( gentity_t *ent );

static vehicleGun_t *GunOf( const gentity_t *ent ) {
	int	i;

	for ( i = 0; i < MAX_VEHICLE_GUNS; i++ ) {
		if ( guns[i].ent == ent && ent->inuse && ent->think == G_VehicleGunThink ) {
			return &guns[i];
		}
	}
	return NULL;
}

void G_InitVehicleGun( gentity_t *vehicle, const char *vehicleType ) {
	vehicleDef_t	def;
	vehicleGun_t	*gun = NULL;
	int				i;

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

// the gun's tag_player with the turret at rest, or nothing if the model has none
static void PlayerTag( gentity_t *ent, vec3_t out ) {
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
	for ( i = 0; i < numBones; i++ ) {
		if ( !Q_stricmp( bones[i].name, "tag_player" ) ) {
			VectorCopy( bones[i].wTrans, out );
		}
	}
}

// a point given forward, left and up of the gun, in the world
static void FromGun( const gentity_t *ent, float forward, float left, float up, vec3_t out ) {
	vec3_t	axis[3];

	AnglesToAxis( ent->s.angles, axis );
	VectorMA( ent->r.currentOrigin, forward, axis[0], out );
	VectorMA( out, left, axis[1], out );
	VectorMA( out, up, axis[2], out );
}

static void PutPlayer( gentity_t *player, const vec3_t origin ) {
	gclient_t	*client = player->client;

	VectorCopy( origin, client->ps.origin );
	VectorClear( client->ps.velocity );
	client->ps.eFlags ^= EF_TELEPORT_BIT;
	BG_PlayerStateToEntityState( &client->ps, &player->s, qfalse );
	VectorCopy( origin, player->r.currentOrigin );
	trap_LinkEntity( player );
}

void G_VehicleGunMount( gentity_t *vehicle, gentity_t *player ) {
	vehicleGun_t	*gun = GunOf( vehicle );
	gclient_t		*client = player->client;
	vec3_t			tag, origin;

	if ( !gun || !client || vehicle->r.ownerNum != ENTITYNUM_NONE ) {
		return;
	}
	VectorCopy( client->ps.origin, gun->savedOrigin );
	vehicle->r.ownerNum = player->s.number;
	BG_TurretMount( &client->ps, vehicle->s.number, TURRET_STAND, vehicle->s.angles[YAW],
		&gun->arcs );
	// the stock game stands the gunner 24 to the right of tag_player
	PlayerTag( vehicle, tag );
	FromGun( vehicle, tag[0], tag[1] - 24, tag[2], origin );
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
	gun->ent->r.ownerNum = ENTITYNUM_NONE;
	if ( player->health > 0 && client->ps.pm_type == PM_NORMAL ) {
		// behind the gun and to its right, on what is under that
		PlayerTag( gun->ent, tag );
		FromGun( gun->ent, tag[0] - 5, tag[1] - 36, 48, start );
		VectorCopy( start, end );
		end[2] -= 128;
		trap_Trace( &tr, start, mins, maxs, end, player->s.number, MASK_PLAYERSOLID );
		PutPlayer( player, tr.startsolid ? gun->savedOrigin : tr.endpos );
	}
	G_Scr_VehicleNotify( gun->ent, "deactivated", 0, player );
	return qtrue;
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
		ent->r.ownerNum = ENTITYNUM_NONE;
		G_Scr_VehicleNotify( ent, "deactivated", 0, player );
	} else if ( player->health <= 0 || player->client->ps.pm_type != PM_NORMAL ) {
		G_VehicleGunDismount( player );
	}
}

#endif
