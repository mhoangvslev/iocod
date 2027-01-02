// Parts of the script layer that need no game state, so that they can be tested
#include "../qcommon/q_shared.h"
#include "../thirdparty/libgsc/include/gsc.h"

int G_ModelIndex( char *name );

void G_Scr_RunLevelMains( gsc_Context *ctx, const char *mapScript, qboolean mapOk,
		const char *gametypeScript, qboolean gametypeOk );
void G_Scr_SetModelState( entityState_t *s, qboolean isClient, char *model );
