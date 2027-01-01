#include "../qcommon/q_shared.h"
#include "g_respawn.h"

/*
A gametype script respawns its own players (self.spawn): it gives them their
weapons and takes its prompt down. g_forcerespawn is only the fallback for a
server with no script running.
*/
qboolean G_ForceRespawnDue( qboolean scripted, int seconds, int now, int diedAt ) {
	return !scripted && seconds > 0 && now > diedAt && now - diedAt > seconds * 1000;
}

/*
Stock gametype scripts count the death themselves (self.deaths++ in their killed
callback), so the engine counting it too would show every death twice.
*/
void G_EngineCountDeath( int *deaths ) {
#ifndef STANDALONE
	( *deaths )++;
#else
	(void)deaths;
#endif
}
