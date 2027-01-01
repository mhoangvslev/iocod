// setClientCvar: the game's "scr_setcvar <name> <value>" server command
#include "cg_local.h"
#include "cg_scrcvar.h"

#ifdef STANDALONE
/*
A server may change only these on the player's PC: what the stock gametype
scripts set. See docs/scripting.md before adding to it.
*/
static const char *serverCvars[] = {
	"cg_hudcompassMaxRange",
	"cg_objectiveText",
	"cl_stance",
	"g_scriptMainMenu",
	"g_scriptQuickMap",
	"scr_showweapontab",
	"ui_weapontab",
};

static qboolean MaySet( const char *name ) {
	int i;

	for ( i = 0; i < ARRAY_LEN( serverCvars ); i++ ) {
		if ( !Q_stricmp( name, serverCvars[i] ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

void CG_ScrSetCvar_ServerCommand( void ) {
	// CG_Argv has one buffer for every argument, so each gets its own here
	char	name[MAX_CVAR_VALUE_STRING];
	char	value[MAX_STRING_CHARS];

	if ( trap_Argc() < 3 ) {
		return;
	}

	trap_Argv( 1, name, sizeof( name ) );
	trap_Argv( 2, value, sizeof( value ) );
	if ( !MaySet( name ) ) {
		CG_Printf( S_COLOR_YELLOW "The server may not set %s\n", name );
		return;
	}

	trap_Cvar_Set( name, value );
}
#endif
