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
	static xmBone_t	bones[5];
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
	strcpy( bones[4].name, "tag_flash" );
	bones[4].parent = 3;
	bones[4].lRot[0] = 1;
	VectorSet( bones[4].lTrans, 244, 0, 0 );
	*numBones = 5;
	return bones;
}
void G_Scr_VehicleNotify( gentity_t *vehicle, const char *name, int s, gentity_t *player ) {
	(void)vehicle; (void)player;
	Q_strncpyz( notified, name, sizeof( notified ) );
	seat = s;
}

int G_SoundIndex( char *name ) {
	return !strcmp( name, "tank_turret_spin" ) ? 3 : !strcmp( name, "shell_whiz" ) ? 4 : 0;
}
static int	stopSounds, bangs;
qboolean G_SoundCommand( char *command, int size, const char *alias, int entityNum,
		const vec3_t origin ) {
	(void)entityNum; (void)origin; (void)command; (void)size;
	if ( !strcmp( alias, "flak88_fire" ) ) {
		bangs++;
	}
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

static int	fireNotifies, flashes;
void G_Scr_EntityNotify( gentity_t *ent, const char *name, gentity_t *player ) {
	(void)ent; (void)player;
	if ( !strcmp( name, "turret_fire" ) ) {
		fireNotifies++;
	}
}
qboolean BG_ParseWeaponDef( const char *name, weaponDef_t *out ) {
	if ( strcmp( name, "shell_mp" ) ) {
		return qfalse;
	}
	memset( out, 0, sizeof( *out ) );
	strcpy( out->weaponType, "projectile" );
	strcpy( out->worldFlashEffect, "flash.efx" );
	strcpy( out->fireSound, "flak88_fire" );
	strcpy( out->projectileSoundBlend1, "shell_whiz" );
	out->fireTime = 4;
	out->projectileSpeed = 10000;
	out->damage = 2500;
	return qtrue;
}
void BG_WeaponMissile( const weaponDef_t *def, const vec3_t forward,
		const vec3_t ownerVelocity, missile_t *missile ) {
	(void)ownerVelocity;
	VectorScale( forward, def->projectileSpeed, missile->velocity );
	missile->fuseMsec = 30000;
	missile->inner = 1000;
	missile->outer = 0;
	missile->radius = 512;
}
int BG_MissileWeapon( const char *weaponType ) { (void)weaponType; return 5; }
static gentity_t	*shell;
gentity_t *G_Spawn( void ) {
	shell = &g_entities[80];
	memset( shell, 0, sizeof( *shell ) );
	shell->inuse = qtrue;
	shell->s.number = 80;
	return shell;
}
void G_ExplodeMissile( gentity_t *ent ) { (void)ent; }
void G_FxMissile( gentity_t *missile, const weaponDef_t *weapon ) { (void)missile; (void)weapon; }
int G_FxRegister( const char *name ) { return !strcmp( name, "flash.efx" ) ? 9 : 0; }
void G_FxPlay( int handle, const vec3_t origin, const vec3_t forward ) {
	(void)origin; (void)forward;
	flashes += handle == 9;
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
	CHECK( gun->s.otherEntityNum == ENTITYNUM_NONE && tank->s.otherEntityNum == ENTITYNUM_NONE );
	aimedAt = tank->hull->s.number;
	CHECK( !G_VehicleGunAimedAt( player ) );
	aimedAt = ENTITYNUM_NONE;
	CHECK( !G_VehicleGunAimedAt( player ) );

	aimedAt = gun->hull->s.number;
	CHECK( G_VehicleGunAimedAt( player ) == gun );
	// the client is told, so that it can show the hint; that is not being on it
	G_VehicleGunHint( player );
	CHECK( BG_TurretHinted( &player->client->ps ) == gun->s.number );
	CHECK( !BG_TurretEntity( &player->client->ps ) );
	aimedAt = ENTITYNUM_NONE;
	G_VehicleGunHint( player );
	CHECK( !BG_TurretHinted( &player->client->ps ) );
	aimedAt = gun->hull->s.number;
	G_VehicleGunMount( gun, player );
	CHECK( BG_TurretEntity( &player->client->ps ) == gun->s.number );
	// 64 behind the gun, 3 to its left and 11.5 up
	CHECK( fabs( player->client->ps.origin[0] - 97 ) < 0.1f );
	CHECK( fabs( player->client->ps.origin[1] - 136 ) < 0.1f );
	CHECK( fabs( player->client->ps.origin[2] - 19.5f ) < 0.1f );
	CHECK( !strcmp( notified, "activated" ) && seat == 1 );
	CHECK( gun->s.otherEntityNum == player->s.number );
	G_VehicleGunHint( player );		// leaves the mount alone
	CHECK( BG_TurretEntity( &player->client->ps ) == gun->s.number );
	CHECK( !BG_TurretHinted( &player->client->ps ) );
	CHECK( !G_VehicleGunAimedAt( other ) );

	CHECK( G_VehicleGunDismount( player ) );
	CHECK( !BG_TurretEntity( &player->client->ps ) );
	// 69 behind and 9 to its right, on the ground
	CHECK( fabs( player->client->ps.origin[0] - 109 ) < 0.1f );
	CHECK( fabs( player->client->ps.origin[1] - 131 ) < 0.1f );
	CHECK( !strcmp( notified, "deactivated" ) );
	CHECK( gun->s.otherEntityNum == ENTITYNUM_NONE );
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

	// attack asks the scripts to fire, which they do with FireTurret
	CHECK( !fireNotifies && G_VehicleGunReady( gun ) && !G_VehicleGunFireTime( gun ) );
	player->client->buttons = BUTTON_ATTACK;
	Run( gun, 50 );
	CHECK( fireNotifies == 1 && !shell );
	CHECK( G_VehicleGunFire( gun ) );
	CHECK( flashes == 1 && bangs == 1 );
	// out of the muzzle, along the barrel: 90 left of a gun facing 90, 30 up
	CHECK( shell && shell->s.eType == ET_MISSILE && shell->r.ownerNum == player->s.number );
	CHECK( fabs( shell->s.pos.trBase[0] - ( gun->r.currentOrigin[0] - 181.3f ) ) < 1 );
	CHECK( fabs( shell->s.pos.trBase[1] - gun->r.currentOrigin[1] ) < 2 );
	CHECK( fabs( shell->s.pos.trBase[2] - ( gun->r.currentOrigin[2] + 192 ) ) < 2 );
	CHECK( fabs( shell->s.pos.trDelta[0] + 8660 ) < 10 );
	CHECK( fabs( shell->s.pos.trDelta[2] - 5000 ) < 60 );
	CHECK( shell->s.loopSound == 4 && ( shell->r.svFlags & SVF_BROADCAST ) );	// it whistles
	CHECK( shell->damage == 2500 && shell->splashDamage == 1000 && shell->splashRadius == 512 );

	// the gun's own fire time before the next
	CHECK( !G_VehicleGunReady( gun ) && G_VehicleGunFireTime( gun ) == 3999 );
	CHECK( !G_VehicleGunFire( gun ) );
	Run( gun, 3950 );
	CHECK( fireNotifies == 1 && G_VehicleGunFireTime( gun ) == 50 );
	Run( gun, 50 );
	CHECK( fireNotifies == 2 && G_VehicleGunReady( gun ) );
	player->client->buttons = 0;
	Run( gun, 100 );
	CHECK( fireNotifies == 2 );

	// nobody on it, nothing to fire
	G_VehicleGunDismount( player );
	CHECK( !G_VehicleGunFire( gun ) );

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
	{
		float	mg[2][4];

		// a jeep's machine gun has a T half the Flak's: 32 by 16 pixels at 1024x768
		BG_VehicleMGMark( mg );
		CHECK( mg[0][0] == 310 && mg[0][1] == 240 && mg[0][2] == 20 && mg[0][3] == 1 );
		CHECK( mg[1][0] == 319.5f && mg[1][1] == 241 && mg[1][2] == 1 && mg[1][3] == 9 );
	}

	return TEST_RESULT();
}
