/*
===========================================================================
g_vehicle_seat.c  --  jeeps and tanks: who sits where

A seat is carried in the player state as a mount is (bg_turret.h), so client
and server agree that its sitter neither walks nor uses their own weapon.
===========================================================================
*/
#ifdef STANDALONE

#include "g_local.h"
#include "g_scr.h"
#include "g_hitbox.h"
#include "g_vehicle_def.h"
#include "g_vehicle_seat.h"
#include "g_vehicle_mg.h"
#include "../qcommon/bg_turret.h"
#include "../qcommon/bg_vehicle_seat.h"
#include "../qcommon/xmodel_file.h"

#define MAX_SEATED_VEHICLES	32
#define MAX_SEATS			6
#define SEAT_RANGE			128.0f	// from the eye to the vehicle's collision
#define SEAT_CHANGE_MSEC	1750	// stock's lockout in a jeep

typedef struct {
	gentity_t	*ent;
	qboolean	tank;
	int			kind;
	int			numSeats;
	int			seat[MAX_SEATS];		// SEAT_*, the driver's first
	int			occupant[MAX_SEATS];	// client number, ENTITYNUM_NONE if free
	int			changeTime[MAX_SEATS];	// when its sitter may move on
	vec3_t		savedOrigin[MAX_SEATS];
} seats_t;

static seats_t	vehicles[MAX_SEATED_VEHICLES];

static void G_VehicleSeatThink( gentity_t *ent );

static seats_t *SeatsOf( const gentity_t *ent ) {
	int	i;

	for ( i = 0; i < MAX_SEATED_VEHICLES; i++ ) {
		if ( vehicles[i].ent == ent && ent->inuse && ent->think == G_VehicleSeatThink ) {
			return &vehicles[i];
		}
	}
	return NULL;
}

static void AddSeat( seats_t *v, int seat ) {
	if ( v->numSeats < MAX_SEATS ) {
		v->seat[v->numSeats] = seat;
		v->occupant[v->numSeats] = ENTITYNUM_NONE;
		v->changeTime[v->numSeats] = 0;
		v->numSeats++;
	}
}

void G_InitVehicleSeats( gentity_t *vehicle, const char *vehicleType ) {
	vehicleDef_t	def;
	seats_t			*v = NULL;
	int				i;

	if ( !vehicleType[0] || !G_LoadVehicleDef( vehicleType, &def )
			|| ( Q_stricmp( def.type, "tank" ) && Q_stricmp( def.type, "4 wheel" ) ) ) {
		return;
	}
	for ( i = 0; i < MAX_SEATED_VEHICLES && !v; i++ ) {
		if ( !vehicles[i].ent || vehicles[i].ent == vehicle || !SeatsOf( vehicles[i].ent ) ) {
			v = &vehicles[i];
		}
	}
	if ( !v ) {
		G_Printf( "too many vehicles\n" );
		return;
	}
	v->ent = vehicle;
	v->tank = !Q_stricmp( def.type, "tank" );
	v->kind = VEHICLE_JEEP;
	for ( i = VEHICLE_JEEP; i < VEHICLE_KINDS; i++ ) {
		if ( !Q_stricmp( def.useHintString, BG_VehicleHintString( i ) ) ) {
			v->kind = i;
		}
	}
	v->numSeats = 0;
	AddSeat( v, SEAT_DRIVER );
	if ( def.hasGunner ) {
		AddSeat( v, SEAT_GUNNER );
	}
	for ( i = 0; i < def.numPassengers; i++ ) {
		AddSeat( v, SEAT_PASSENGER );
	}
	G_InitVehicleMG( vehicle, &def );
	vehicle->think = G_VehicleSeatThink;
	vehicle->nextthink = level.time + 1;
}

static int FreeSeat( const seats_t *v ) {
	int	i;

	for ( i = 0; i < v->numSeats; i++ ) {
		if ( v->occupant[i] == ENTITYNUM_NONE ) {
			return i;
		}
	}
	return -1;
}

gentity_t *G_VehicleSeatAimedAt( gentity_t *player ) {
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
	VectorMA( eye, SEAT_RANGE, forward, end );
	trap_Trace( &tr, eye, NULL, NULL, end, player->s.number, MASK_SOLID | CONTENTS_PLAYERCLIP );
	if ( tr.fraction >= 1.0f ) {
		return NULL;
	}
	for ( i = 0; i < MAX_SEATED_VEHICLES; i++ ) {
		gentity_t	*ent = vehicles[i].ent;

		if ( ent && SeatsOf( ent ) && ent->hull && ent->hull->s.number == tr.entityNum
				&& FreeSeat( &vehicles[i] ) >= 0 ) {
			return ent;
		}
	}
	return NULL;
}

void G_VehicleSeatHint( gentity_t *player ) {
	gentity_t	*ent = G_VehicleSeatAimedAt( player );

	if ( ent ) {
		BG_TurretHint( &player->client->ps, ent->s.number, SeatsOf( ent )->kind );
	}
}

// a point given forward, left and up of the vehicle, tilted as it stands
static void FromVehicle( const gentity_t *ent, const vec3_t local, vec3_t out ) {
	vec3_t	axis[3];
	int		i;

	AnglesToAxis( ent->s.angles, axis );
	VectorCopy( ent->r.currentOrigin, out );
	for ( i = 0; i < 3; i++ ) {
		VectorMA( out, local[i], axis[i], out );
	}
}

static void ModelTag( gentity_t *ent, const char *name, vec3_t out ) {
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
	G_VehicleMGAim( ent, bones, numBones );		// a jeep's gunner goes round with the gun
	for ( i = 0; i < numBones; i++ ) {
		if ( !Q_stricmp( bones[i].name, name ) ) {
			VectorCopy( bones[i].wTrans, out );
		}
	}
}

// where a sitter's feet are: on the seat's tag, but in a tank below it
static void SeatPlace( const seats_t *v, int seat, vec3_t out ) {
	vec3_t	local;

	if ( seat == SEAT_PASSENGER ) {
		ModelTag( v->ent, "tag_passenger", local );
	} else if ( seat == SEAT_DRIVER ) {
		ModelTag( v->ent, "tag_player", local );
		if ( v->tank ) {
			local[2] -= 20;
		}
	} else if ( v->tank ) {
		ModelTag( v->ent, "tag_secondary_player", local );
		local[0] += 10;
		local[1] += 5;
		local[2] -= 39;
	} else {
		ModelTag( v->ent, "tag_secondary_player", local );
	}
	FromVehicle( v->ent, local, out );
}

// what others draw a seated body from
static void ShowSeat( gentity_t *player, int vehicleNum, int seat ) {
	player->s.otherEntityNum = vehicleNum;
	player->s.otherEntityNum2 = seat;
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

// into seat index i, with the view it allows
static void Sit( seats_t *v, int i, gentity_t *player ) {
	playerState_t	*ps = &player->client->ps;
	int				seat = v->seat[i];
	turretArcs_t	arcs = { 180, 180, 60, 60 };
	vec3_t			origin, angles;

	// as far as the stock game lets a jeep's crew look
	if ( !v->tank && seat == SEAT_DRIVER ) {
		arcs.left = arcs.right = 30;
	} else if ( seat == SEAT_PASSENGER ) {
		arcs.left = arcs.right = 70;
	} else if ( !v->tank && seat == SEAT_GUNNER ) {
		arcs.top = arcs.bottom = 30;
	}
	v->occupant[i] = player->s.number;
	v->changeTime[i] = level.time + SEAT_CHANGE_MSEC;
	BG_TurretMount( ps, v->ent->s.number, TURRET_STAND, v->ent->s.angles[YAW], &arcs );
	BG_TurretSetSeat( ps, seat );
	ShowSeat( player, v->ent->s.number, seat );
	SeatPlace( v, seat, origin );
	PutPlayer( player, origin );
	VectorSet( angles, 0, v->ent->s.angles[YAW], 0 );	// facing ahead
	SetClientViewAngle( player, angles );
	G_Scr_VehicleNotify( v->ent, "activated", seat, player );
}

void G_VehicleSeatEnter( gentity_t *vehicle, gentity_t *player ) {
	seats_t	*v = SeatsOf( vehicle );
	int		i;

	if ( !v || !player->client || ( i = FreeSeat( v ) ) < 0 ) {
		return;
	}
	VectorCopy( player->client->ps.origin, v->savedOrigin[i] );
	Sit( v, i, player );
}

// the vehicle and seat index of a sitter
static seats_t *SeatedIn( gentity_t *player, int *index ) {
	gclient_t	*client = player->client;
	seats_t		*v;
	int			i, num;

	num = client && BG_TurretSeat( &client->ps ) ? BG_TurretEntity( &client->ps ) : 0;
	v = num ? SeatsOf( &g_entities[num] ) : NULL;
	for ( i = 0; v && i < v->numSeats; i++ ) {
		if ( v->occupant[i] == player->s.number ) {
			*index = i;
			return v;
		}
	}
	return NULL;
}

void G_VehicleSeatChange( gentity_t *player, int dir ) {
	int		from, i, n;
	seats_t	*v = SeatedIn( player, &from );

	if ( !v || level.time < v->changeTime[from] ) {
		return;
	}
	for ( n = 1; n < v->numSeats; n++ ) {
		i = ( from + ( dir < 0 ? v->numSeats - n : n ) ) % v->numSeats;
		if ( v->occupant[i] == ENTITYNUM_NONE ) {
			v->occupant[from] = ENTITYNUM_NONE;
			VectorCopy( v->savedOrigin[from], v->savedOrigin[i] );
			// the scripts take the old seat's HUD down and put the new one up
			G_Scr_VehicleNotify( v->ent, "deactivated", 0, player );
			Sit( v, i, player );
			return;
		}
	}
}

// onto the ground beside the vehicle: the stock place for the seat, or another
// seat's if there is no room there
static void StepOut( const seats_t *v, int i, gentity_t *player ) {
	// forward, left: where the stock game sets down each seat's sitter
	static const float	jeep[3][2] = { { 15, 120 }, { -175, 6 }, { 15, -120 } };
	static const float	tank[2][2] = { { -15, 145 }, { 227, -41 } };
	const float			( *places )[2] = v->tank ? tank : jeep;
	int					numPlaces = v->tank ? 2 : 3;
	int					first = v->tank ? v->seat[i] == SEAT_GUNNER : v->seat[i] - 1;
	vec3_t				mins = { -15, -15, 0 }, maxs = { 15, 15, 70 };
	// the driver's side, the other, then behind
	static const int	order[3] = { 0, 2, 1 };
	int					n, k;

	for ( n = -1; n < numPlaces; n++ ) {
		vec3_t	local, start, end;
		trace_t	tr;

		k = n < 0 ? first : v->tank ? n : order[n];
		if ( n >= 0 && k == first ) {
			continue;
		}
		VectorSet( local, places[k][0], places[k][1], 48 );
		FromVehicle( v->ent, local, start );
		VectorCopy( start, end );
		end[2] -= 128;
		trap_Trace( &tr, start, mins, maxs, end, player->s.number, MASK_PLAYERSOLID );
		if ( !tr.startsolid ) {
			PutPlayer( player, tr.endpos );
			return;
		}
	}
	PutPlayer( player, v->savedOrigin[i] );
}

int G_VehicleSeatLeave( gentity_t *player ) {
	int		i;
	seats_t	*v = SeatedIn( player, &i );

	if ( !v ) {
		return qfalse;
	}
	v->occupant[i] = ENTITYNUM_NONE;
	BG_TurretDismount( &player->client->ps );
	ShowSeat( player, 0, 0 );
	if ( player->health > 0 && player->client->ps.pm_type == PM_NORMAL ) {
		StepOut( v, i, player );
	}
	G_Scr_VehicleNotify( v->ent, "deactivated", 0, player );
	return qtrue;
}

static void G_VehicleSeatThink( gentity_t *ent ) {
	seats_t	*v = SeatsOf( ent );
	int			i;
	gentity_t	*gunner = NULL;
	int			gunnerSeat = 0;

	ent->nextthink = level.time + 1;
	for ( i = 0; v && i < v->numSeats; i++ ) {
		gentity_t	*player;

		if ( v->occupant[i] == ENTITYNUM_NONE ) {
			continue;
		}
		player = &g_entities[v->occupant[i]];
		if ( !player->inuse || !player->client || player->client->pers.connected != CON_CONNECTED
				|| BG_TurretEntity( &player->client->ps ) != ent->s.number ) {
			// gone, or spawned anew
			v->occupant[i] = ENTITYNUM_NONE;
			ShowSeat( player, 0, 0 );
			G_Scr_VehicleNotify( ent, "deactivated", 0, player );
		} else if ( player->health <= 0 || player->client->ps.pm_type != PM_NORMAL ) {
			G_VehicleSeatLeave( player );
		} else if ( v->seat[i] == SEAT_GUNNER ) {
			gunner = player;
			gunnerSeat = i;
		}
	}
	G_VehicleMGThink( ent, gunner );
	if ( gunner ) {
		vec3_t	origin;

		// where the gun has swung their place, sliding rather than jumping
		SeatPlace( v, gunnerSeat, origin );
		VectorCopy( origin, gunner->client->ps.origin );
		VectorClear( gunner->client->ps.velocity );
		BG_PlayerStateToEntityState( &gunner->client->ps, &gunner->s, qfalse );
		VectorCopy( origin, gunner->r.currentOrigin );
		trap_LinkEntity( gunner );
	}
}

#endif
