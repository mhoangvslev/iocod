#include "g_local.h"
#include "g_fx.h"
#include "g_sound.h"
#include "../qcommon/bg_impacts.h"

static char	fxNames[MAX_SCRIPT_EFFECTS][MAX_QPATH];
static int	fxCount;
static impactTable_t	impacts;
static qboolean			impactsLoaded;

void G_FxReset( void ) {
	memset( fxNames, 0, sizeof( fxNames ) );
	fxCount = 0;
	impacts.count = 0;
	impactsLoaded = qfalse;
}

int G_FxRegister( const char *name ) {
	int		i;

	if ( !name || !name[0] ) {
		return 0;
	}
	for ( i = 0; i < fxCount; i++ ) {
		if ( !Q_stricmp( fxNames[i], name ) ) {
			return i + 1;
		}
	}
	if ( fxCount >= MAX_SCRIPT_EFFECTS ) {
		G_Printf( "loadfx: no room for %s (max %i)\n", name, MAX_SCRIPT_EFFECTS );
		return 0;
	}
	Q_strncpyz( fxNames[fxCount], name, sizeof( fxNames[0] ) );
	trap_SetConfigstring( CS_EFFECTS + fxCount, fxNames[fxCount] );
	return ++fxCount;
}

void G_FxPlay( int handle, const vec3_t origin, const vec3_t forward ) {
	gentity_t	*event;
	vec3_t		at;

	if ( handle < 1 || handle > fxCount ) {
		return;
	}
	VectorCopy( origin, at );
	event = G_TempEntity( at, EV_PLAY_FX );
	event->s.eventParm = handle;
	if ( forward ) {
		VectorCopy( forward, event->s.origin2 );
		VectorNormalize( event->s.origin2 );
	} else {
		VectorSet( event->s.origin2, 0, 0, 1 );
	}
}

static void LoadImpacts( void ) {
	// the second is UO's, for mortars, smoke grenades and the like
	static const char	*files[] = { "fx/iw_impacts.csv", "fx/gmi_impacts.csv" };
	static char			text[65536];
	int					i;

	impactsLoaded = qtrue;
	for ( i = 0; i < ARRAY_LEN( files ); i++ ) {
		fileHandle_t	file = 0;
		int				len = trap_FS_FOpenFile( files[i], &file, FS_READ );

		if ( len > 0 && len < sizeof( text ) ) {
			trap_FS_Read( text, len, file );
			text[len] = 0;
			BG_ParseImpacts( text, &impacts );
		} else if ( len >= (int)sizeof( text ) ) {
			G_Printf( "%s is too long\n", files[i] );
		}
		if ( file ) {
			trap_FS_FCloseFile( file );
		}
	}
}

static int TableEffect( const char *type, int surfaceFlags ) {
	if ( !impactsLoaded ) {
		LoadImpacts();
	}
	return G_FxRegister( BG_ImpactEffect( &impacts, type, surfaceFlags ) );
}

void G_FxBulletImpact( const char *weaponClass, const vec3_t origin, const vec3_t normal, int surfaceFlags ) {
	if ( !weaponClass[0] || ( surfaceFlags & ( SURF_SKY | SURF_NOIMPACT ) ) ) {
		return;
	}
	// mounted guns have no rows of their own
	if ( !Q_stricmp( weaponClass, "turret" ) ) {
		weaponClass = "hmg";
	}
	G_FxPlay( TableEffect( va( "bullet_%s_normal", weaponClass ), surfaceFlags ), origin, normal );
}

void G_FxMissile( struct gentity_s *missile, const weaponDef_t *weapon ) {
	missile->explosionFx = G_FxRegister( weapon->projExplosionEffect );
	Q_strncpyz( missile->explosionType, weapon->projExplosionType, sizeof( missile->explosionType ) );
	Q_strncpyz( missile->explosionSound, weapon->projExplosionSound, sizeof( missile->explosionSound ) );
	missile->cloth = weapon->cloth;
	missile->s.modelindex = weapon->projectileModel[0] ?
		G_ModelIndex( (char *)weapon->projectileModel ) : 0;
}

void G_FxExplode( struct gentity_s *missile, const vec3_t normal, int surfaceFlags ) {
	int		handle = missile->explosionFx;
	char	type[64], command[MAX_STRING_CHARS];
	const char	*alias;

	if ( !handle && missile->explosionType[0] ) {
		BG_ImpactExplodeType( type, sizeof( type ), missile->explosionType );
		handle = TableEffect( type, surfaceFlags );
	}
	G_FxPlay( handle, missile->r.currentOrigin, normal );

	// a grenade or rocket with no bang of its own has its type's, by surface
	alias = missile->explosionSound;
	if ( !alias[0] && ( !Q_stricmp( missile->explosionType, "grenade" ) ||
			!Q_stricmp( missile->explosionType, "rocket" ) ) ) {
		Com_sprintf( type, sizeof( type ), "%s_explode_%s", missile->explosionType,
			BG_SoundSurfaceName( surfaceFlags ) );
		alias = type;
	}

	// generic1 tells the clients not to play the usual bang
	if ( G_SoundCommand( command, sizeof( command ), alias,
			missile->s.number, missile->r.currentOrigin ) ) {
		trap_SendServerCommand( -1, command );
		missile->s.generic1 = 1;
	}
	missile->s.modelindex = 0;
}

void G_FxExplodeAtRest( struct gentity_s *missile, const vec3_t normal ) {
	trace_t	ground;
	vec3_t	above, below;

	VectorCopy( missile->r.currentOrigin, above );
	above[2] += 4;			// snapping may have put the origin in the ground
	VectorCopy( missile->r.currentOrigin, below );
	below[2] -= 16;
	trap_Trace( &ground, above, NULL, NULL, below, missile->s.number, MASK_SHOT );
	G_FxExplode( missile, normal, ground.fraction < 1.0f ? ground.surfaceFlags : 0 );
}
