/*
===========================================================================
g_vehicle_mg.c  --  the machine gun a jeep's or tank's gunner works

The gun follows the view.  Holding fire notifies turret_gunner_fire, and the
map's script answers with fireGunner(), as for the Flak 88.  Heat is a map
machine gun's (bg_turret.h), with the numbers of the weapon file.
===========================================================================
*/
#ifdef STANDALONE

#include "g_local.h"
#include "g_scr.h"
#include "g_hitbox.h"
#include "g_sound.h"
#include "g_fx.h"
#include "g_vehicle_mg.h"
#include "g_turret.h"
#include "../qcommon/bg_turret.h"
#include "../qcommon/bg_weapon_cod1.h"
#include "../qcommon/bg_vehicle_seat.h"
#include "../qcommon/xmodel_file.h"

#define MAX_VEHICLE_MGS		32

typedef struct {
	gentity_t		*ent;
	weaponDef_t		wd;
	turretHeat_t	heat;
	vec3_t			aim;		// pitch and yaw in the vehicle's space
	float			up, down;	// degrees of elevation and depression
	qboolean		shotDue;
} vehicleMG_t;

static vehicleMG_t	mgs[MAX_VEHICLE_MGS];

static vehicleMG_t *MGOf( const gentity_t *ent ) {
	int	i;

	for ( i = 0; i < MAX_VEHICLE_MGS; i++ ) {
		if ( mgs[i].ent == ent && ent->inuse ) {
			return &mgs[i];
		}
	}
	return NULL;
}

// What cgame needs: the weapon, how far the gun goes up and down, and the
// effects at the muzzle for the gunner and for others.  The map guns fill
// CS_TURRETS from the start; these are one for each string, from the end.
static int InfoIndex( const char *info ) {
	static char	infos[MAX_TURRETS][MAX_INFO_STRING / 4];
	int			i;

	for ( i = 0; i < MAX_TURRETS - 1; i++ ) {
		if ( !infos[i][0] || !strcmp( infos[i], info ) ) {
			break;
		}
	}
	Q_strncpyz( infos[i], info, sizeof( infos[i] ) );
	// set again each time: a new map starts with empty strings
	trap_SetConfigstring( CS_TURRETS + MAX_TURRETS - 1 - i, info );
	return MAX_TURRETS - 1 - i;
}

void G_InitVehicleMG( gentity_t *vehicle, const vehicleDef_t *def ) {
	vehicleMG_t	*mg = NULL;
	weaponDef_t	wd;
	int			i;

	vehicle->s.time2 = 0;
	for ( i = 0; i < MAX_VEHICLE_MGS; i++ ) {
		if ( mgs[i].ent == vehicle ) {
			mgs[i].ent = NULL;
		}
	}
	if ( !def->hasGunner || !def->turretGunnerWeapon[0]
			|| !BG_ParseWeaponDef( def->turretGunnerWeapon, &wd ) ) {
		return;
	}
	for ( i = 0; i < MAX_VEHICLE_MGS && !mg; i++ ) {
		if ( !mgs[i].ent || !mgs[i].ent->inuse ) {
			mg = &mgs[i];
		}
	}
	if ( !mg ) {
		G_Printf( "too many vehicle machine guns\n" );
		return;
	}
	memset( mg, 0, sizeof( *mg ) );
	mg->ent = vehicle;
	mg->wd = wd;
	mg->up = Com_Clamp( 0, 90, def->turretGunnerVertSpanUp );
	mg->down = Com_Clamp( 0, 90, def->turretGunnerVertSpanDown );
	vehicle->s.time2 = InfoIndex( va( "w\\%s\\u\\%g\\d\\%g\\v\\%d\\o\\%d", def->turretGunnerWeapon,
		mg->up, mg->down, G_FxRegister( wd.viewFlashEffect ),
		G_FxRegister( wd.worldFlashEffect ) ) ) + 1;
}

void G_VehicleMGAim( const gentity_t *vehicle, xmBone_t *bones, int numBones ) {
	vehicleMG_t	*mg = MGOf( vehicle );

	if ( mg ) {
		XModel_AimCrewGun( bones, numBones, mg->aim );
	}
}

// the view in the vehicle's space, as far up and down as the gun goes
static void Aim( vehicleMG_t *mg, const gentity_t *gunner ) {
	vec3_t	axis[3], forward, local;
	int		i;

	AnglesToAxis( mg->ent->s.angles, axis );
	AngleVectors( gunner->client->ps.viewangles, forward, NULL, NULL );
	for ( i = 0; i < 3; i++ ) {
		local[i] = DotProduct( forward, axis[i] );
	}
	vectoangles( local, mg->aim );
	mg->aim[PITCH] = Com_Clamp( -mg->up, mg->down, AngleNormalize180( mg->aim[PITCH] ) );
	mg->aim[YAW] = AngleNormalize180( mg->aim[YAW] );
}

void G_VehicleMGThink( gentity_t *vehicle, gentity_t *gunner ) {
	vehicleMG_t	*mg = MGOf( vehicle );
	int			events;

	if ( !mg ) {
		return;
	}
	if ( gunner ) {
		Aim( mg, gunner );
	}
	events = BG_TurretStep( &mg->heat, BG_WeaponFireMsec( &mg->wd ), mg->wd.fireHeat,
		mg->wd.cooldownRate, gunner && ( gunner->client->buttons & BUTTON_ATTACK ),
		level.time - level.previousTime );
	if ( events & TURRET_OVERHEATED ) {
		char	command[MAX_STRING_CHARS];

		if ( G_SoundCommand( command, sizeof( command ), "mg_overheat_vehicle",
				vehicle->s.number, vehicle->r.currentOrigin ) ) {
			trap_SendServerCommand( -1, command );
		}
	}
	mg->shotDue = ( events & TURRET_SHOT ) != 0;
	if ( mg->shotDue ) {
		G_Scr_EntityNotify( vehicle, "turret_gunner_fire", NULL );
	}
}

// the muzzle in the world, and the way the gun points
static qboolean Muzzle( const vehicleMG_t *mg, vec3_t muzzle, vec3_t angles ) {
	static xmBone_t	bones[XMODEL_MAX_BONES];
	const xmBone_t	*bind;
	vec3_t			axis[3], local, forward, world;
	int				i, j, numBones;

	bind = G_ModelBones( G_ModelIndex( mg->ent->model ), &numBones );
	if ( !bind ) {
		return qfalse;
	}
	memcpy( bones, bind, sizeof( *bones ) * numBones );
	XModel_RestTurret( bones, numBones );
	XModel_AimCrewGun( bones, numBones, mg->aim );
	for ( i = 0; i < numBones && Q_stricmp( bones[i].name, "tag_secondary_flash" ); i++ ) {
	}
	if ( i == numBones ) {
		return qfalse;
	}
	AnglesToAxis( mg->ent->s.angles, axis );
	VectorCopy( mg->ent->r.currentOrigin, muzzle );
	AngleVectors( mg->aim, local, NULL, NULL );
	VectorClear( forward );
	for ( j = 0; j < 3; j++ ) {
		VectorMA( muzzle, bones[i].wTrans[j], axis[j], muzzle );
		VectorMA( forward, local[j], axis[j], forward );
	}
	vectoangles( forward, world );
	VectorSet( angles, AngleNormalize180( world[PITCH] ), world[YAW], 0 );
	return qtrue;
}

void G_VehicleFireGunner( gentity_t *vehicle ) {
	vehicleMG_t	*mg = MGOf( vehicle );
	gentity_t	*gunner;
	vec3_t		muzzle, angles;
	int			i;

	if ( !mg || !mg->shotDue ) {
		return;
	}
	mg->shotDue = qfalse;
	// the gunner is whoever others draw in the gunner's seat here
	for ( i = 0, gunner = g_entities; i < MAX_CLIENTS; i++, gunner++ ) {
		if ( gunner->inuse && gunner->client && gunner->s.otherEntityNum == vehicle->s.number
				&& gunner->s.otherEntityNum2 == SEAT_GUNNER ) {
			break;
		}
	}
	if ( i == MAX_CLIENTS || !Muzzle( mg, muzzle, angles ) ) {
		return;
	}
	G_AddEvent( vehicle, EV_FIRE_WEAPON, 0 );
	G_FireTurretBullet( gunner, vehicle, muzzle, muzzle, angles, mg->wd.damage, &mg->wd );
}

float G_VehicleGunnerHeat( const gentity_t *vehicle ) {
	vehicleMG_t	*mg = MGOf( vehicle );

	return mg ? Com_Clamp( 0, 1, mg->heat.heat ) : 0;
}

qboolean G_VehicleGunnerOverheating( const gentity_t *vehicle ) {
	vehicleMG_t	*mg = MGOf( vehicle );

	return mg && mg->heat.overheated;
}

#endif
