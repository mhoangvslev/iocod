// The client game leaves the gametype of a server running here alone
#include "../code/cgame/cg_gametype.h"
#include "test.h"

static char gametype[64];

void trap_Cvar_Set(const char *var_name, const char *value) {
	if (!Q_stricmp(var_name, "g_gametype")) {
		Q_strncpyz(gametype, value, sizeof(gametype));
	}
}

static void ALocalServersNameIsKept(void) {
	Q_strncpyz(gametype, "ctf", sizeof(gametype));
	CG_SetGametypeCvar(0, qtrue);
	CHECK(!strcmp(gametype, "ctf"));
}

static void ARemoteServersNumberIsSet(void) {
	gametype[0] = '\0';
	CG_SetGametypeCvar(3, qfalse);
	CHECK(!strcmp(gametype, "3"));
}

int main(void) {
	ALocalServersNameIsKept();
	ARemoteServersNumberIsSet();
	return TEST_RESULT();
}
