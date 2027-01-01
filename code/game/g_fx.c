#include "g_local.h"
#include "g_fx.h"

static char	fxNames[MAX_SCRIPT_EFFECTS][MAX_QPATH];
static int	fxCount;

void G_FxReset( void ) {
	memset( fxNames, 0, sizeof( fxNames ) );
	fxCount = 0;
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

void G_FxExplode( const struct gentity_s *missile, const vec3_t normal ) {
	G_FxPlay( missile->explosionFx, missile->r.currentOrigin, normal );
}
