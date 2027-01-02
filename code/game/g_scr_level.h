// Parts of the script layer that need no game state, so that they can be tested
#include "../qcommon/q_shared.h"
#include "../thirdparty/libgsc/include/gsc.h"

int G_ModelIndex( char *name );

void G_Scr_RunLevelMains( gsc_Context *ctx, const char *mapScript, qboolean mapOk,
		const char *gametypeScript, qboolean gametypeOk );
// A level without a gametype: its script runs when the first player is in.
// Holding NULL forgets a script that is still waiting.
void G_Scr_HoldLevelMain( const char *script );
void G_Scr_RunHeldLevelMain( gsc_Context *ctx );
void G_Scr_SetModelState( entityState_t *s, qboolean isClient, char *model );
