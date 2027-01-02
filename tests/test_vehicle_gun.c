// Getting on and off a Flak 88: the gun and its numbers here are made up to
// match how the stock game places the gunner (docs/vehicles.md)
#include <math.h>
#include "g_local.h"
#include "g_scr.h"
#include "g_hitbox.h"
#include "g_vehicle_gun.h"
#include "../qcommon/bg_turret.h"
#include "test.h"

gentity_t		g_entities[MAX_GENTITIES];
level_locals_t	level;

static gclient_t	clients[2];
static int			aimedAt;			// what the eye's ray hits
static qboolean		blocked;			// no room to get off
static char			notified[32];
static int			seat;

void trap_Trace( trace_t *tr, const vec3_t start, const vec3_t mins, const vec3_t maxs,
		const vec3_t end, int passEntityNum, int contentMask ) {
	(void)passEntityNum;
	memset( tr, 0, sizeof( *tr ) );
	if ( !mins && Distance( start, end ) > 1000 ) {
		// what the gunner's crosshair is on: nothing, far off
		tr->fraction = 1.0f;
		VectorCopy( end, tr->endpos );
		return;
	}
	if ( !mins ) {
		// the look: a short ray that clip brushes stop
		CHECK( contentMask & CONTENTS_PLAYERCLIP );
		CHECK( fabs( Distance( start, end ) - VEHICLE_GUN_RANGE ) < 0.1f );
		tr->entityNum = aimedAt;
		tr->fraction = aimedAt == ENTITYNUM_NONE ? 1.0f : 0.5f;
		return;
	}
	CHECK( maxs != NULL );
	tr->startsolid = blocked;
	tr->fraction = 0.5f;
	VectorCopy( start, tr->endpos );
	tr->endpos[2] = 0;		// the ground
}
void trap_LinkEntity( gentity_t *ent ) { VectorCopy( ent->s.origin, ent->s.origin ); }
void SetClientViewAngle( gentity_t *ent, vec3_t angle ) {
	VectorCopy( angle, ent->client->ps.viewangles );
}
void BG_PlayerStateToEntityState( playerState_t *ps, entityState_t *s, qboolean snap ) {
	(void)ps; (void)s; (void)snap;
}
int G_ModelIndex( char *name ) { (void)name; return 7; }
const xmBone_t *G_ModelBones( int modelindex, int *numBones ) {
	static xmBone_t	bones[4];
	int				i;

	CHECK( modelindex == 7 );
	memset( bones, 0, sizeof( bones ) );
	strcpy( bones[0].name, "tag_body" );
	strcpy( bones[1].name, "tag_turret" );
	strcpy( bones[2].name, "tag_player" );
	for ( i = 0; i < 3; i++ ) {
		bones[i].parent = i - 1;
		bones[i].lRot[0] = 1;
	}
	// saved with the turret turned, which the game takes no notice of
	bones[1].lRot[0] = 0.98f;
	bones[1].lRot[3] = -0.199f;
	VectorSet( bones[2].lTrans, -64, 27, 11.5f );
	strcpy( bones[3].name, "tag_barrel" );
	bones[3].parent = 1;
	bones[3].lRot[0] = 1;
	VectorSet( bones[3].lTrans, -30, 0, 70 );
	*numBones = 4;
	return bones;
}
void G_Scr_VehicleNotify( gentity_t *vehicle, const char *name, int s, gentity_t *player ) {
	(void)vehicle; (void)player;
	Q_strncpyz( notified, name, sizeof( notified ) );
	seat = s;
}

int G_SoundIndex( char *name ) { return !strcmp( name, "tank_turret_spin" ) ? 3 : 0; }
static int	stopSounds;
qboolean G_SoundCommand( char *command, int size, const char *alias, int entityNum,
		const vec3_t origin ) {
	(void)entityNum; (void)origin; (void)command; (void)size;
	if ( !strcmp( alias, "tank_turret_stop" ) ) {
		stopSounds++;
	}
	return qfalse;
}
void trap_SendServerCommand( int clientNum, const char *text ) { (void)clientNum; (void)text; }

// server frames of 50 ms
static void Run( gentity_t *gun, int msec ) {
	for ( ; msec > 0; msec -= 50 ) {
		level.previousTime = level.time;
		level.time += 50;
		gun->think( gun );
	}
}

static gentity_t *Player( int num ) {
	gentity_t	*ent = &g_entities[num];

	memset( &clients[num], 0, sizeof( clients[num] ) );
	ent->inuse = qtrue;
	ent->s.number = num;
	ent->client = &clients[num];
	ent->health = 100;
	ent->client->pers.connected = CON_CONNECTED;
	ent->client->ps.viewheight = 60;
	ent->client->ps.groundEntityNum = ENTITYNUM_WORLD;
	VectorSet( ent->client->ps.origin, 50, 60, 0 );
	return ent;
}

static float	placedArc;	// the map entity's harc

static gentity_t *Vehicle( int num, const char *type, int hull ) {
	gentity_t	*ent = &g_entities[num];

	ent->inuse = qtrue;
	ent->s.number = num;
	ent->model = "xmodel/gun";
	// facing +y
	VectorSet( ent->s.angles, 0, 90, 0 );
	VectorSet( ent->r.currentOrigin, 100, 200, 8 );
	G_InitVehicleGun( ent, type, placedArc );
	ent->hull = &g_entities[hull];
	g_entities[hull].inuse = qtrue;
	g_entities[hull].s.number = hull;
	return ent;
}

static const char	gunDef[] = "VEHICLEFILE\\type\\artillery\\turretWeapon\\shell_mp"
	"\\turretHorizSpanLeft\\180\\turretHorizSpanRight\\180\\turretVertSpanUp\\60"
	"\\turretVertSpanDown\\10\\turretRotRate\\20"
	"\\turretSpinSnd\\tank_turret_spin\\turretStopSnd\\tank_turret_stop";
static const char	tankDef[] = "VEHICLEFILE\\type\\tank\\turretWeapon\\shell_mp";

int main( void ) {
	gentity_t	*gun, *tank, *player, *other;

	level.num_entities = 100;
	Stub_AddData( "vehicles/gun_mp", gunDef, strlen( gunDef ) );
	Stub_AddData( "vehicles/tank_mp", tankDef, strlen( tankDef ) );
	gun = Vehicle( 70, "gun_mp", 71 );
	tank = Vehicle( 72, "tank_mp", 73 );
	player = Player( 0 );
	other = Player( 1 );

	// a tank is not got on like this, and a look elsewhere finds nothing
	aimedAt = tank->hull->s.number;
	CHECK( !G_VehicleGunAimedAt( player ) );
	aimedAt = ENTITYNUM_NONE;
	CHECK( !G_VehicleGunAimedAt( player ) );

	aimedAt = gun->hull->s.number;
	CHECK( G_VehicleGunAimedAt( player ) == gun );
	G_VehicleGunMount( gun, player );
	CHECK( BG_TurretEntity( &player->client->ps ) == gun->s.number );
	// 64 behind the gun, 3 to its left and 11.5 up
	CHECK( fabs( player->client->ps.origin[0] - 97 ) < 0.1f );
	CHECK( fabs( player->client->ps.origin[1] - 136 ) < 0.1f );
	CHECK( fabs( player->client->ps.origin[2] - 19.5f ) < 0.1f );
	CHECK( !strcmp( notified, "activated" ) && seat == 1 );
	CHECK( !G_VehicleGunAimedAt( other ) );

	CHECK( G_VehicleGunDismount( player ) );
	CHECK( !BG_TurretEntity( &player->client->ps ) );
	// 69 behind and 9 to its right, on the ground
	CHECK( fabs( player->client->ps.origin[0] - 109 ) < 0.1f );
	CHECK( fabs( player->client->ps.origin[1] - 131 ) < 0.1f );
	CHECK( !strcmp( notified, "deactivated" ) );
	CHECK( !G_VehicleGunDismount( player ) );

	// with no room there, back to where they got on from
	VectorSet( player->client->ps.origin, 50, 60, 0 );
	G_VehicleGunMount( gun, player );
	blocked = qtrue;
	G_VehicleGunDismount( player );
	CHECK( player->client->ps.origin[0] == 50 && player->client->ps.origin[1] == 60 );
	blocked = qfalse;

	// a gunner who dies leaves the gun free
	G_VehicleGunMount( gun, player );
	player->health = 0;
	CHECK( gun->think != NULL );
	if ( gun->think ) {
		gun->think( gun );
	}
	CHECK( !BG_TurretEntity( &player->client->ps ) );
	CHECK( G_VehicleGunAimedAt( other ) == gun );
	// the gun comes round to the view at 20 degrees a second, and up
	player = Player( 0 );
	gun->s.angles2[YAW] = 0;
	G_VehicleGunMount( gun, player );
	VectorSet( player->client->ps.viewangles, -30, 180, 0 );	// 90 to its left
	Run( gun, 1000 );
	CHECK( fabs( gun->s.angles2[YAW] - 20 ) < 0.1f );
	CHECK( fabs( gun->s.angles2[PITCH] + 20 ) < 0.1f );
	CHECK( gun->s.loopSound == 3 && !stopSounds );
	// the gunner goes round with it: 64 behind and 3 left of a gun facing 110
	CHECK( fabs( player->client->ps.origin[0] - ( 100 + 64 * 0.3420f - 3 * 0.9397f ) ) < 0.1f );
	CHECK( fabs( player->client->ps.origin[1] - ( 200 - 64 * 0.9397f - 3 * 0.3420f ) ) < 0.1f );
	Run( gun, 4000 );
	CHECK( fabs( gun->s.angles2[YAW] - 90 ) < 0.5f );
	CHECK( fabs( gun->s.angles2[PITCH] + 30 ) < 0.5f );
	CHECK( !gun->s.loopSound && stopSounds == 1 );
	G_VehicleGunDismount( player );

	// a map can hold a gun to an arc either side of how it is placed, while
	// the gunner still looks where they like
	placedArc = 30;
	gun = Vehicle( 74, "gun_mp", 75 );
	G_VehicleGunMount( gun, player );
	VectorSet( player->client->ps.viewangles, 0, 180, 0 );		// 90 to its left
	Run( gun, 5000 );
	CHECK( fabs( gun->s.angles2[YAW] - 30 ) < 0.1f );
	CHECK( !gun->s.loopSound );
	VectorSet( player->client->ps.viewangles, 0, -45, 0 );		// 135 to its right
	Run( gun, 5000 );
	CHECK( fabs( gun->s.angles2[YAW] + 30 ) < 0.1f );
	return TEST_RESULT();
}
