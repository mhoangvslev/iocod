// Getting into jeeps and tanks, changing seat and getting out.  The places are
// the model tags the stock game puts people on (docs/vehicles.md).
#include <math.h>
#include "g_local.h"
#include "g_scr.h"
#include "g_hitbox.h"
#include "g_vehicle_seat.h"
#include "../qcommon/bg_turret.h"
#include "../qcommon/bg_vehicle_seat.h"
#include "test.h"

gentity_t		g_entities[MAX_GENTITIES];
level_locals_t	level;

static gclient_t	clients[4];
static int			aimedAt;
static int			blockedSides;	// get-out places with no room, first tried first
static char			notified[32];
static int			notifiedSeat;
static int			deactivations;

void trap_Trace( trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask ) {
	(void)passEntityNum; (void)maxs; (void)contentMask;
	memset( tr, 0, sizeof( *tr ) );
	if ( !mins ) {
		tr->entityNum = aimedAt;
		tr->fraction = aimedAt == ENTITYNUM_NONE ? 1.0f : 0.5f;
		return;
	}
	tr->startsolid = blockedSides > 0;
	blockedSides--;
	tr->fraction = 0.5f;
	VectorCopy( start, tr->endpos );
	tr->endpos[2] = 0;
	(void)end;
}
void trap_LinkEntity( gentity_t *ent ) { (void)ent; }
void SetClientViewAngle( gentity_t *ent, vec3_t angle ) {
	VectorCopy( angle, ent->client->ps.viewangles );
}
void BG_PlayerStateToEntityState( playerState_t *ps, entityState_t *s, qboolean snap ) {
	(void)ps; (void)s; (void)snap;
}
int G_ModelIndex( char *name ) { return strstr( name, "tank" ) ? 8 : 7; }

static void Tag( xmBone_t *bone, const char *name, float x, float y, float z ) {
	memset( bone, 0, sizeof( *bone ) );
	strcpy( bone->name, name );
	bone->parent = 0;
	bone->lRot[0] = 1;
	VectorSet( bone->lTrans, x, y, z );
}
const xmBone_t *G_ModelBones( int modelindex, int *numBones ) {
	static xmBone_t	bones[5];

	memset( bones, 0, sizeof( bones ) );
	strcpy( bones[0].name, "tag_body" );
	bones[0].parent = -1;
	bones[0].lRot[0] = 1;
	Tag( &bones[1], "tag_player", modelindex == 8 ? 0 : -1, modelindex == 8 ? 0 : 20, modelindex == 8 ? 87 : 37 );
	Tag( &bones[2], "tag_secondary_player", -52, 1, 30 );
	Tag( &bones[3], "tag_secondary_view", 13, -20, 144 );
	Tag( &bones[4], "tag_passenger", -1, -23, 37 );
	*numBones = modelindex == 8 ? 4 : 5;
	return bones;
}
void G_Scr_VehicleNotify( gentity_t *vehicle, const char *name, int s, gentity_t *player ) {
	(void)vehicle; (void)player;
	Q_strncpyz( notified, name, sizeof( notified ) );
	notifiedSeat = s;
	deactivations += !strcmp( name, "deactivated" );
}

static gentity_t *Player( int num ) {
	gentity_t	*ent = &g_entities[num];

	ent->inuse = qtrue;
	ent->s.number = num;
	ent->client = &clients[num];
	ent->health = 100;
	ent->client->pers.connected = CON_CONNECTED;
	ent->client->ps.clientNum = num;
	ent->client->ps.viewheight = 60;
	ent->client->ps.groundEntityNum = ENTITYNUM_WORLD;
	VectorSet( ent->client->ps.origin, 500, 500, 0 );
	return ent;
}

static gentity_t *Vehicle( int num, const char *type, char *model, int hull ) {
	gentity_t	*ent = &g_entities[num];

	ent->inuse = qtrue;
	ent->s.number = num;
	ent->model = model;
	VectorSet( ent->s.angles, 0, 90, 0 );		// facing +y, so left is -x
	VectorSet( ent->r.currentOrigin, 100, 200, 10 );
	G_InitVehicleSeats( ent, type );
	ent->hull = &g_entities[hull];
	g_entities[hull].inuse = qtrue;
	g_entities[hull].s.number = hull;
	return ent;
}

#define AT( p, x, y, z ) ( fabs( (p)->client->ps.origin[0] - (x) ) < 0.1f \
	&& fabs( (p)->client->ps.origin[1] - (y) ) < 0.1f && fabs( (p)->client->ps.origin[2] - (z) ) < 0.1f )

static const char	jeepDef[] = "VEHICLEFILE\\type\\4 wheel\\hasGunner\\1\\numPassengers\\1"
	"\\useHintString\\GMI_VEHICLE_JEEP_HINT";
static const char	tankDef[] = "VEHICLEFILE\\type\\tank\\hasGunner\\1"
	"\\useHintString\\GMI_VEHICLE_SHERMAN_HINT";

static void Think( gentity_t *vehicle, int msec ) {
	level.time += msec;
	vehicle->think( vehicle );
}

int main( void ) {
	gentity_t	*jeep, *tank, *a, *b, *c, *d;
	playerState_t	*ps;

	level.num_entities = 100;
	level.time = 1000;
	Stub_AddData( "vehicles/jeep_mp", jeepDef, strlen( jeepDef ) );
	Stub_AddData( "vehicles/tank_mp", tankDef, strlen( tankDef ) );
	jeep = Vehicle( 70, "jeep_mp", "xmodel/jeep", 71 );
	tank = Vehicle( 72, "tank_mp", "xmodel/tank", 73 );
	a = Player( 0 );
	b = Player( 1 );
	c = Player( 2 );
	d = Player( 3 );
	ps = &a->client->ps;

	aimedAt = ENTITYNUM_NONE;
	CHECK( !G_VehicleSeatAimedAt( a ) );
	aimedAt = jeep->hull->s.number;
	CHECK( G_VehicleSeatAimedAt( a ) == jeep );
	G_VehicleSeatHint( a );
	CHECK( BG_TurretHinted( ps ) == jeep->s.number && BG_TurretHintKind( ps ) == VEHICLE_JEEP );
	{
		playerState_t	probe = { 0 };
		int				kind;

		for ( kind = 0; kind < VEHICLE_KINDS; kind++ ) {
			BG_TurretHint( &probe, 4095, kind );
			CHECK( BG_TurretHintKind( &probe ) == kind && BG_TurretHinted( &probe ) == 4095 );
			CHECK( !BG_TurretSeat( &probe ) && !BG_TurretEntity( &probe ) );
		}
	}
	CHECK( !strcmp( BG_VehicleHintString( VEHICLE_JEEP ), "GMI_VEHICLE_JEEP_HINT" ) );

	// an empty vehicle gives the driver's seat, on tag_player
	G_VehicleSeatEnter( jeep, a );
	CHECK( BG_TurretEntity( ps ) == jeep->s.number && BG_TurretSeat( ps ) == SEAT_DRIVER );
	CHECK( AT( a, 80, 199, 47 ) );
	CHECK( a->client->ps.viewangles[YAW] == 90 && !a->client->ps.viewangles[PITCH] );	// ahead
	CHECK( !strcmp( notified, "activated" ) && notifiedSeat == SEAT_DRIVER );
	// the next two get the gun and the passenger's place, a fourth nothing
	G_VehicleSeatEnter( jeep, b );
	CHECK( BG_TurretSeat( &b->client->ps ) == SEAT_GUNNER && AT( b, 99, 148, 40 ) );
	G_VehicleSeatEnter( jeep, c );
	CHECK( BG_TurretSeat( &c->client->ps ) == SEAT_PASSENGER && AT( c, 123, 199, 47 ) );
	CHECK( !G_VehicleSeatAimedAt( d ) );

	// no free seat to change to
	G_VehicleSeatChange( a, 1 );
	CHECK( BG_TurretSeat( ps ) == SEAT_DRIVER );

	// use gets out, beside the seat
	CHECK( G_VehicleSeatLeave( b ) );
	CHECK( !BG_TurretEntity( &b->client->ps ) && !strcmp( notified, "deactivated" ) );
	CHECK( AT( b, 94, 25, 0 ) );		// 175 behind
	CHECK( !G_VehicleSeatLeave( b ) );

	// on to the free gun, and not again for a moment
	level.time += 1000;
	deactivations = 0;
	G_VehicleSeatChange( a, 1 );
	CHECK( deactivations == 1 );	// off the old seat's HUD first
	CHECK( BG_TurretSeat( ps ) == SEAT_GUNNER && AT( a, 99, 148, 40 ) );
	CHECK( notifiedSeat == SEAT_GUNNER );
	G_VehicleSeatChange( a, 1 );
	CHECK( BG_TurretSeat( ps ) == SEAT_GUNNER );
	level.time += 600;		// a wheel spun gives one change, not several
	G_VehicleSeatChange( a, -1 );
	CHECK( BG_TurretSeat( ps ) == SEAT_GUNNER );
	level.time += 150;
	G_VehicleSeatChange( a, -1 );		// back
	CHECK( BG_TurretSeat( ps ) == SEAT_DRIVER );

	// with no room on the driver's side, the other
	blockedSides = 1;
	CHECK( G_VehicleSeatLeave( a ) );
	CHECK( AT( a, 220, 215, 0 ) );		// 120 right and 15 ahead
	blockedSides = 0;

	// a tank has a driver, low in the hull, and a gunner on top
	G_VehicleSeatEnter( tank, a );
	CHECK( BG_TurretSeat( ps ) == SEAT_DRIVER && AT( a, 100, 200, 77 ) );
	level.time += 1000;
	G_VehicleSeatChange( a, -1 );
	CHECK( BG_TurretSeat( ps ) == SEAT_GUNNER && AT( a, 120, 213, 99 ) );
	G_VehicleSeatHint( a );
	CHECK( !BG_TurretHinted( ps ) && BG_TurretSeat( ps ) == SEAT_GUNNER );

	// the dead get out, and one who spawned anew leaves the seat free
	a->health = 0;
	Think( tank, 50 );
	CHECK( !BG_TurretEntity( ps ) );
	BG_TurretDismount( &c->client->ps );
	Think( jeep, 50 );
	aimedAt = jeep->hull->s.number;
	a->health = 100;
	ps->groundEntityNum = ENTITYNUM_WORLD;
	G_VehicleSeatEnter( jeep, a );
	CHECK( BG_TurretSeat( ps ) == SEAT_DRIVER );
	G_VehicleSeatEnter( jeep, d );
	G_VehicleSeatEnter( jeep, b );
	CHECK( BG_TurretSeat( &b->client->ps ) == SEAT_PASSENGER );
	// the diagram of the seats, where the stance icon is on foot
	CHECK( !strcmp( BG_VehicleSeatIcon( SEAT_DRIVER, qfalse ), "gfx/hud/hud@jeep_driver_1" ) );
	CHECK( !strcmp( BG_VehicleSeatIcon( SEAT_GUNNER, qfalse ), "gfx/hud/hud@jeep_gunner_1" ) );
	CHECK( !strcmp( BG_VehicleSeatIcon( SEAT_PASSENGER, qfalse ), "gfx/hud/hud@jeep_passenger_1" ) );
	CHECK( !strcmp( BG_VehicleSeatIcon( SEAT_DRIVER, qtrue ), "gfx/hud/hud@tank_maingun" ) );
	CHECK( !strcmp( BG_VehicleSeatIcon( SEAT_GUNNER, qtrue ), "gfx/hud/hud@tank_machinegun" ) );
	// a passenger's ammo counter sits above the vehicle's bars
	CHECK( BG_VehicleAmmoRaise( 6, SEAT_PASSENGER ) == 21 );	// backdrop
	CHECK( BG_VehicleAmmoRaise( 5, SEAT_PASSENGER ) == 20 );	// counts
	CHECK( BG_VehicleAmmoRaise( 83, SEAT_PASSENGER ) == 20 );	// fire mode
	CHECK( BG_VehicleAmmoRaise( 20, SEAT_PASSENGER ) == 0 );
	CHECK( BG_VehicleAmmoRaise( 6, 0 ) == 0 );
	return TEST_RESULT();
}
