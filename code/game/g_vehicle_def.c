/* A VEHICLEFILE header, then \key\value pairs. */
#include <stddef.h>
#include <stdlib.h>

#include "g_vehicle_def.h"

extern int  trap_FS_FOpenFile( const char *qpath, fileHandle_t *f, fsMode_t mode );
extern void trap_FS_Read( void *buffer, int len, fileHandle_t f );
extern void trap_FS_FCloseFile( fileHandle_t f );

#define VEHICLE_FILE_MAX 8192
#define MPH 17.6f			/* inches per second */

typedef enum { VF_INT, VF_FLOAT, VF_SPEED, VF_STRING } vehicleFieldType_t;

typedef struct {
	const char			*key;
	size_t				offset, size;
	vehicleFieldType_t	type;
} vehicleField_t;

#define FIELD(name, type) \
	{ #name, offsetof( vehicleDef_t, name ), sizeof( ((vehicleDef_t *)0)->name ), type }

static const vehicleField_t fields[] = {
	FIELD( type, VF_STRING ), FIELD( steerWheels, VF_INT ), FIELD( texureScroll, VF_INT ),
	FIELD( texureScrollScale, VF_FLOAT ), FIELD( quadBarrel, VF_INT ), FIELD( hasGunner, VF_INT ),
	FIELD( numPassengers, VF_INT ), FIELD( useHintString, VF_STRING ),
	FIELD( maxSpeed, VF_SPEED ), FIELD( accel, VF_SPEED ), FIELD( rotRate, VF_FLOAT ),
	FIELD( rotAccel, VF_FLOAT ), FIELD( maxBodyPitch, VF_FLOAT ), FIELD( maxBodyRoll, VF_FLOAT ),
	FIELD( suspensionTravel, VF_FLOAT ), FIELD( accelFwdRollDegrees, VF_FLOAT ),
	FIELD( accelSideRollDegrees, VF_FLOAT ), FIELD( accelSpringTension, VF_FLOAT ),
	FIELD( stepsize, VF_FLOAT ),
	FIELD( minsX, VF_FLOAT ), FIELD( minsY, VF_FLOAT ), FIELD( minsZ, VF_FLOAT ),
	FIELD( maxsX, VF_FLOAT ), FIELD( maxsY, VF_FLOAT ), FIELD( maxsZ, VF_FLOAT ),
	FIELD( collisionFrontDist, VF_FLOAT ), FIELD( collisionBackDist, VF_FLOAT ),
	FIELD( collisionDamage, VF_FLOAT ), FIELD( collisionSpeed, VF_SPEED ),
	FIELD( bulletDamage, VF_INT ), FIELD( grenadeDamage, VF_INT ), FIELD( projectileDamage, VF_INT ),
	FIELD( dmgScaleFront, VF_FLOAT ), FIELD( dmgScaleSide, VF_FLOAT ),
	FIELD( dmgScaleBehind, VF_FLOAT ), FIELD( dmgScaleUnder, VF_FLOAT ),
	FIELD( dmgScaleBullet, VF_FLOAT ),
	FIELD( turretWeapon, VF_STRING ), FIELD( turretAltWeapon, VF_STRING ),
	FIELD( turretHorizSpanLeft, VF_FLOAT ), FIELD( turretHorizSpanRight, VF_FLOAT ),
	FIELD( turretVertSpanUp, VF_FLOAT ), FIELD( turretVertSpanDown, VF_FLOAT ),
	FIELD( turretRotRate, VF_FLOAT ), FIELD( turretGunnerWeapon, VF_STRING ),
	FIELD( turretGunnerHorizSpanLeft, VF_FLOAT ), FIELD( turretGunnerHorizSpanRight, VF_FLOAT ),
	FIELD( turretGunnerVertSpanUp, VF_FLOAT ), FIELD( turretGunnerVertSpanDown, VF_FLOAT ),
	FIELD( turretGunnerRotRate, VF_FLOAT ),
	FIELD( lowIdleSnd, VF_STRING ), FIELD( highIdleSnd, VF_STRING ),
	FIELD( lowEngineSnd, VF_STRING ), FIELD( highEngineSnd, VF_STRING ),
	FIELD( engineSndSpeed, VF_SPEED ), FIELD( turretSpinSnd, VF_STRING ),
	FIELD( turretStopSnd, VF_STRING ), FIELD( impactSnd, VF_STRING ),
};

static void SetField( vehicleDef_t *out, const char *key, const char *value )
{
	size_t i;

	for ( i = 0; i < sizeof( fields ) / sizeof( fields[0] ); i++ ) {
		void *to = (char *)out + fields[i].offset;

		if ( Q_stricmp( key, fields[i].key ) ) {
			continue;
		}
		switch ( fields[i].type ) {
		case VF_INT:	*(int *)to = atoi( value ); break;
		case VF_FLOAT:	*(float *)to = (float)atof( value ); break;
		case VF_SPEED:	*(float *)to = (float)atof( value ) * MPH; break;
		case VF_STRING:	Q_strncpyz( to, value, (int)fields[i].size ); break;
		}
		return;
	}
}

/* Copies up to the next backslash and returns where it stopped */
static const char *Token( const char *p, char *out, size_t size )
{
	size_t n = 0;

	for ( ; *p && *p != '\\'; p++ ) {
		if ( n + 1 < size ) {
			out[n++] = *p;
		}
	}
	out[n] = '\0';
	return p;
}

qboolean G_LoadVehicleDef( const char *name, vehicleDef_t *out )
{
	static char		text[VEHICLE_FILE_MAX + 1];
	char			key[64], value[MAX_QPATH];
	const char		*p;
	fileHandle_t	f = 0;
	int				len;

	len = trap_FS_FOpenFile( va( "vehicles/%s", name ), &f, FS_READ );
	if ( len <= 0 || len > VEHICLE_FILE_MAX ) {
		if ( f ) {
			trap_FS_FCloseFile( f );
		}
		return qfalse;
	}
	trap_FS_Read( text, len, f );
	trap_FS_FCloseFile( f );
	text[len] = '\0';

	if ( Q_strncmp( text, "VEHICLEFILE", 11 ) ) {
		return qfalse;
	}

	Com_Memset( out, 0, sizeof( *out ) );
	for ( p = text + 11; *p == '\\'; ) {
		p = Token( p + 1, key, sizeof( key ) );
		value[0] = '\0';
		if ( *p == '\\' ) {
			p = Token( p + 1, value, sizeof( value ) );
		}
		/* a newline may end the file */
		value[strcspn( value, "\r\n" )] = '\0';
		SetField( out, key, value );
	}
	return qtrue;
}

qboolean G_VehicleDrops( const char *name ) {
	vehicleDef_t	def;

	return !name[0] || !G_LoadVehicleDef( name, &def ) || Q_stricmp( def.type, "artillery" );
}
