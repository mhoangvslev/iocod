// A script's setClientCvar reaches the client's cvar of that name with that value
#include "test.h"
#include "q_shared.h"
#include "../cgame/cg_scrcvar.h"

static const char	*args[3] = { "scr_setcvar", "", "" };
static int			argCount = 3;
static char			setName[MAX_STRING_CHARS], setValue[MAX_STRING_CHARS];

int trap_Argc( void ) {
	return argCount;
}

void trap_Argv( int n, char *buffer, int bufferLength ) {
	Q_strncpyz( buffer, n < argCount ? args[n] : "", bufferLength );
}

void QDECL CG_Printf( const char *msg, ... ) {
}

void trap_Cvar_Set( const char *name, const char *value ) {
	Q_strncpyz( setName, name, sizeof( setName ) );
	Q_strncpyz( setValue, value, sizeof( setValue ) );
}

// as cg_main.c: one buffer, overwritten by the next call
const char *CG_Argv( int arg ) {
	static char buffer[MAX_STRING_CHARS];

	trap_Argv( arg, buffer, sizeof( buffer ) );
	return buffer;
}

static void SetsTheNamedCvar( void ) {
	args[1] = "cg_objectiveText";
	args[2] = "DM_KILL_OTHER_PLAYERS";
	CG_ScrSetCvar_ServerCommand();
	CHECK( !strcmp( setName, "cg_objectiveText" ) );
	CHECK( !strcmp( setValue, "DM_KILL_OTHER_PLAYERS" ) );
}

static void ClearsACvar( void ) {
	args[1] = "g_scriptMainMenu";
	args[2] = "";
	CG_ScrSetCvar_ServerCommand();
	CHECK( !strcmp( setName, "g_scriptMainMenu" ) );
	CHECK( !strcmp( setValue, "" ) );
}

static void IgnoresAShortCommand( void ) {
	setName[0] = 0;
	argCount = 2;
	CG_ScrSetCvar_ServerCommand();
	CHECK( !setName[0] );
	argCount = 3;
}

// every cvar the stock scripts set, and no other
static void SetsOnlyTheSafeList( void ) {
	static const char *safe[] = { "cg_hudcompassMaxRange", "cg_objectiveText", "cl_stance",
		"g_scriptMainMenu", "g_scriptQuickMap", "scr_showweapontab", "ui_weapontab",
		"UI_WeaponTab" };	// cvar names ignore case
	static const char *unsafe[] = { "name", "rconPassword", "com_maxfps", "cl_allowDownload",
		"sensitivity", "fs_game", "cg_objectiveText2", "ui_weapon", "" };
	int i;

	for ( i = 0; i < ARRAY_LEN( safe ); i++ ) {
		setName[0] = 0;
		args[1] = safe[i];
		args[2] = "1";
		CG_ScrSetCvar_ServerCommand();
		CHECK( !strcmp( setName, safe[i] ) );
	}
	for ( i = 0; i < ARRAY_LEN( unsafe ); i++ ) {
		setName[0] = 0;
		args[1] = unsafe[i];
		CG_ScrSetCvar_ServerCommand();
		CHECK( !setName[0] );
	}
}

int main( void ) {
	SetsTheNamedCvar();
	ClearsACvar();
	IgnoresAShortCommand();
	SetsOnlyTheSafeList();
	return TEST_RESULT();
}
