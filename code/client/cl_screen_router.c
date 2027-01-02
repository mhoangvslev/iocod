#include "cl_screen_router.h"

static struct {
	char					name[MAX_QPATH];
	const screenOverride_t	*override;
} screens[MAX_SCREEN_OVERRIDES];
static int	numScreens;

static const screenOverride_t *FindScreen( const char *name ) {
	int	i;

	for ( i = 0; i < numScreens; i++ ) {
		if ( !Q_stricmp( screens[i].name, name ) ) {
			return screens[i].override;
		}
	}
	return NULL;
}

qboolean CL_ScreenRegister( const char *name, const screenOverride_t *override ) {
	if ( numScreens >= MAX_SCREEN_OVERRIDES || FindScreen( name ) ) {
		return qfalse;
	}
	Q_strncpyz( screens[numScreens].name, name, sizeof( screens[0].name ) );
	screens[numScreens].override = override;
	numScreens++;
	return qtrue;
}

void CL_ScreenClear( void ) {
	numScreens = 0;
}

qboolean CL_ScreenShow( const char *name ) {
	const screenOverride_t	*override = FindScreen( name );

	return override && override->show( name );
}

// closemenu with no name closes everything
static void HideScreens( const char *name ) {
	int	i;

	for ( i = 0; i < numScreens; i++ ) {
		if ( screens[i].override->hide && ( !name[0] || !Q_stricmp( screens[i].name, name ) ) ) {
			screens[i].override->hide( name[0] ? name : NULL );
		}
	}
}

qboolean CL_ScreenCommand( const char *cmd, const char *arg ) {
	if ( !Q_stricmp( cmd, "openmenu" ) ) {
		return arg[0] && CL_ScreenShow( arg );
	}
	if ( !Q_stricmp( cmd, "closemenu" ) ) {
		HideScreens( arg );
	}
	return qfalse;
}
