// Which cvars a server may set on a client through the systeminfo configstring
#include "test.h"

#include "../code/client/cl_systeminfo.h"

int main( void ) {
	// everything the engine and game themselves send
	static const char *needed[] = {
		"sv_serverid", "sv_cheats", "sv_pure", "sv_paks", "sv_pakNames",
		"sv_referencedPaks", "sv_referencedPakNames", "sv_voipProtocol",
		"fs_game", "timescale", "g_synchronousClients", "pmove_fixed", "pmove_msec"
	};
	static const char *refused[] = {
		"name", "password", "rconPassword", "cl_allowDownload", "cl_dlURL",
		"sensitivity", "com_maxfps", "cl_anonymous", "activateAction", ""
	};
	int i;

	for ( i = 0; i < ARRAY_LEN( needed ); i++ ) {
		CHECK( CL_SystemInfoCvarAllowed( needed[i] ) );
	}
	for ( i = 0; i < ARRAY_LEN( refused ); i++ ) {
		CHECK( !CL_SystemInfoCvarAllowed( refused[i] ) );
	}
	CHECK( CL_SystemInfoCvarAllowed( "SV_PURE" ) );

	return TEST_RESULT();
}
