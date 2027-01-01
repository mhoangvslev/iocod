#include "cl_systeminfo.h"

// Everything the engine and game send through CS_SYSTEMINFO (CVAR_SYSTEMINFO
// on the server). A server sets nothing else on a client by this path.
static const char *systemInfoCvars[] = {
	"fs_game",
	"g_synchronousClients",
	"pmove_fixed",
	"pmove_msec",
	"sv_cheats",
	"sv_pakNames",
	"sv_paks",
	"sv_pure",
	"sv_referencedPakNames",
	"sv_referencedPaks",
	"sv_serverid",
	"sv_voipProtocol",
	"timescale"
};

qboolean CL_SystemInfoCvarAllowed( const char *name ) {
	int i;

	for ( i = 0; i < ARRAY_LEN( systemInfoCvars ); i++ ) {
		if ( !Q_stricmp( name, systemInfoCvars[i] ) ) {
			return qtrue;
		}
	}
	return qfalse;
}
